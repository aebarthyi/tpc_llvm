// loop_unroll(4) on loops that count down with a constant trip count
// (LOOP start > bound, step -1, compare >): the machine unroller took them for
// never taken and left them alone, where Habana's compiler unrolls them. The
// third loop's 30 rows leave a remainder of 2 for unaligned_trip_count.
//
// DIFFTEST: arch gaudi2 gaudi3
// DIFFTEST: in  f32 64 128 1
// DIFFTEST: out f32 64 128 1
// DIFFTEST: out f32 64 128 1
// DIFFTEST: out f32 64 128 1
// DIFFTEST: index-space 1 1 1

void main(tensor in, tensor o0, tensor o1, tensor o2) {
  int5 c = 0;
  float64 acc = 0;
  #pragma loop_unroll(4)
  for (int row = 127; row >= 0; --row) {
    c[1] = row;
    acc = acc * 0.5f + v_f32_ld_tnsr_b(c, in);
    v_f32_st_tnsr(c, o0, acc);
  }
  #pragma loop_unroll(4)
  for (int row = 128; row > 0; --row) {
    c[1] = row - 1;
    v_f32_st_tnsr(c, o1, v_f32_ld_tnsr_b(c, in) * (float)row);
  }
  #pragma loop_unroll(4) unaligned_trip_count
  for (int row = 99; row > 69; --row) {
    c[1] = row;
    v_f32_st_tnsr(c, o2, v_f32_ld_tnsr_b(c, in) - 1.0f);
  }
}
