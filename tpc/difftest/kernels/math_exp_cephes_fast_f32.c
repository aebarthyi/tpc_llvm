// exp_cephes_fast_f32 on: a strided sweep of all 2^32 bit patterns (stride 16411),
// every exponent field with edge and scattered mantissas of both signs,
// 8192 consecutive patterns around each of 0.0, 1e-30, -1e-30, 1.0, -1.0, 10.0, -10.0, 50.0,
// and random values in -80..80.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 1024 range=-80,80
// DIFFTEST: out f32 64 4096
// DIFFTEST: out f32 64 256
// DIFFTEST: out f32 64 1024
// DIFFTEST: out f32 64 1024
// DIFFTEST: index-space 4096

// Bit patterns with exponent field e: sign from lane bit 0, mantissa from
// lane >> 1: 0..3, the top 4, 0x400000..1, 0x3fffff..e, then scattered.
static inline int64 families(int e, int64 lane) {
  const int64 k = lane >> 1;
  int64 m = ((k << 18) | (k << 11) | (k << 4) | k) ^ 0x2b5a3c;
  m = v_i32_sel_less_i32_b(k, 12, 0x3fffff - (k - 10), m, 0, 0, 1, 0);
  m = v_i32_sel_less_i32_b(k, 10, 0x400000 + (k - 8), m, 0, 0, 1, 0);
  m = v_i32_sel_less_i32_b(k, 8, 0x7fffff - (k - 4), m, 0, 0, 1, 0);
  m = v_i32_sel_less_i32_b(k, 4, k, m, 0, 0, 1, 0);
  m &= 0x7fffff;
  return m | (e << 23) | ((lane & 1) << 31);
}

void main(tensor in, tensor sweep, tensor family, tensor near, tensor range) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int64 lane = as_int64(read_lane_id_4b_b());
  int5 c = 0;
  for (int r = start[0]; r < end[0]; r++) {
    c[1] = r;
    const int64 s = (lane + r * 64) * 16411;
    v_f32_st_tnsr(c, sweep, exp_cephes_fast_f32(*(const float64 *)&s));
    if (r < 256) {
      const int64 f = families(r, lane);
      v_f32_st_tnsr(c, family, exp_cephes_fast_f32(*(const float64 *)&f));
    }
    if (r < 1024) {
      const int k = r >> 7;
      const int base = k == 0 ? 0x00000000 : (k == 1 ? 0x0da24260 : (k == 2 ? 0x8da24260 : (k == 3 ? 0x3f800000 : (k == 4 ? 0xbf800000 : (k == 5 ? 0x41200000 : (k == 6 ? 0xc1200000 : (0x42480000)))))));
      const int64 n = lane + ((r & 127) * 64 + base - 4096);
      v_f32_st_tnsr(c, near, exp_cephes_fast_f32(*(const float64 *)&n));
      v_f32_st_tnsr(c, range, exp_cephes_fast_f32(v_f32_ld_tnsr_b(c, in)));
    }
  }
}
