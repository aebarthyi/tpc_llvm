// Inner loops over a share of the rows, as kernels split work among workers:
// their start and end come from the outer loop, and they run -2 to 5 times, so
// some outer iterations have nothing to do. Such a loop keeps its own check for
// no iterations, which skips the unrolled or pipelined loop and the loop for the
// rest at once. A sum carried in order and a scatter by an index list (unrolled
// at run time), and a stepped store from the worker's start (pipelined), with
// values carried past them by the outer loop.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 1024 16
// DIFFTEST: in  i32 64 32
// DIFFTEST: out f32 64 17 4
// DIFFTEST: out i32 64 32 4
// DIFFTEST: out i32 640 16 4
// DIFFTEST: index-space 1 4
// DIFFTEST: scalar i32 3

void main(tensor in, tensor ini, tensor out, tensor outi, tensor outs, int k) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int64 lanes = (int64)V_LANE_ID_32;
  int list[32];
#pragma loop_unroll(1)
  for (int j = 0; j < 32; j++) list[j] = (j * 5 + k) & 31;
  for (int w = start[1]; w < end[1]; w++) {
    int5 c = {0, 0, 0, 0, 0}, o = {0, 0, w, 0, 0}, q = {0, 0, w, 0, 0};
    for (int j = 0; j < 32; j++) {
      q[1] = j;
      v_i32_st_tnsr(q, outi, 0);
    }
    for (int r = 0; r < 16; r++)
      for (int x = 0; x < 640; x += 64)
        v_i32_st_tnsr((int5){x, r, w, 0, 0}, outs, 0);
    float64 total = 1.0f;
    int64 count = 0;
    for (int r = 0; r < 16; r++) {
      const int lo = r + w, hi = lo + ((r * 5 + w * 3) & 7) - 2;
      float64 s = total * 0.5f;
      for (int j = lo; j < hi; j++) {
        c[0] = (j * 64) & 1023;
        c[1] = j & 15;
        s = s * 0.75f + v_f32_ld_tnsr_b(c, in);
      }
      total = total + s;
      o[1] = r;
      v_f32_st_tnsr(o, out, s);

      c[0] = 0;
      c[1] = r;
      const int64 v = v_i32_ld_tnsr_b(c, ini) + count;
      for (int j = lo; j < hi; j++) {
        q[1] = list[j & 31];
        v_i32_st_tnsr(q, outi, v + j);
      }
      count = count + (hi > lo ? hi - lo : 0);

      for (int x = (w + r) * 64; x < k * 192; x += 4 * 64) {
        int64 ids = v_i32_sel_less_i32_b(lanes + x, k * 100, lanes + x, -1);
        v_i32_st_tnsr((int5){x, r, w, 0, 0}, outs, ids);
      }
    }
    o[1] = 16;
    v_f32_st_tnsr(o, out, total);
  }
}
