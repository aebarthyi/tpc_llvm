// pow_f32(x, y): every exponent field of x with edge and scattered
// mantissas of both signs against 32 special values of y (zeros, +-1,
// +-2, +-0.5, small integers, infinities, NaNs, denormals, the largest
// values; lane l of index j has special (l + j) mod 32), the same for y
// against 32 special values of x, random bit
// patterns of both, random x in -10..10 with random y in
// -10..10, the same with y rounded to an integer, and random
// bit patterns of x with both kinds of y.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 1024
// DIFFTEST: in  u32 64 1024
// DIFFTEST: in  f32 64 1024 range=-10,10
// DIFFTEST: in  f32 64 1024 range=-10,10
// DIFFTEST: out f32 64 256 32
// DIFFTEST: out f32 64 256 32
// DIFFTEST: out f32 64 1024
// DIFFTEST: out f32 64 1024
// DIFFTEST: out f32 64 1024
// DIFFTEST: out f32 64 1024
// DIFFTEST: out f32 64 1024
// DIFFTEST: index-space 1024 32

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

void main(tensor bx, tensor by, tensor rx, tensor ry,
          tensor every_x, tensor every_y, tensor bits, tensor range, tensor int_y,
          tensor bits_range, tensor bits_int_y) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int64 lane = as_int64(read_lane_id_4b_b());
  int5 c = 0;
  for (int j = start[1]; j < end[1]; j++) {
    c[2] = j;
    const int64 idx = (lane + j) & 31;
    int64 vb = (int)0xc0e00000;
    vb = v_i32_sel_eq_i32_b(idx, 30, (int)0x3dcccccd, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 29, (int)0x007fffff, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 28, (int)0xbfc00000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 27, (int)0x3fc00000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 26, (int)0xc2c80000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 25, (int)0x42c80000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 24, (int)0x3a83126f, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 23, (int)0x402df854, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 22, (int)0x3f802000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 21, (int)0x3f7fc000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 20, (int)0x00800000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 19, (int)0xff7fffff, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 18, (int)0x7f7fffff, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 17, (int)0x80000001, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 16, (int)0x00000001, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 15, (int)0xffc00001, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 14, (int)0x7fc00000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 13, (int)0xff800000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 12, (int)0x7f800000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 11, (int)0xc1200000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 10, (int)0x41200000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 9, (int)0xc0400000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 8, (int)0x40400000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 7, (int)0xbf000000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 6, (int)0x3f000000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 5, (int)0xc0000000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 4, (int)0x40000000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 3, (int)0xbf800000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 2, (int)0x3f800000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 1, (int)0x80000000, vb, 0, 0, 1, 0);
    vb = v_i32_sel_eq_i32_b(idx, 0, (int)0x00000000, vb, 0, 0, 1, 0);
    int64 ve = (int)0xc1700000;
    ve = v_i32_sel_eq_i32_b(idx, 30, (int)0x4b800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 29, (int)0x41800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 28, (int)0x40e00000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 27, (int)0x3eaaaaab, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 26, (int)0x3dcccccd, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 25, (int)0x3a83126f, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 24, (int)0xc3150000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 23, (int)0xc2fc0000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 22, (int)0x43000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 21, (int)0x42fe0000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 20, (int)0xff7fffff, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 19, (int)0x7f7fffff, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 18, (int)0x00000001, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 17, (int)0xffc00001, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 16, (int)0x7fc00000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 15, (int)0xff800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 14, (int)0x7f800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 13, (int)0xc1200000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 12, (int)0x41200000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 11, (int)0xbfc00000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 10, (int)0x3fc00000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 9, (int)0xc0400000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 8, (int)0x40400000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 7, (int)0xbf000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 6, (int)0x3f000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 5, (int)0xc0000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 4, (int)0x40000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 3, (int)0xbf800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 2, (int)0x3f800000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 1, (int)0x80000000, ve, 0, 0, 1, 0);
    ve = v_i32_sel_eq_i32_b(idx, 0, (int)0x00000000, ve, 0, 0, 1, 0);
    for (int r = start[0]; r < end[0]; r++) {
      c[1] = r;
      const int64 f = families(r & 255, lane);
      int5 d = 0;
      d[1] = r;
      // One call site for every case, so that -O0 code fits in vector memory.
      for (int k = r < 256 ? 0 : 2; k < (j == 0 ? 7 : 2); k++) {
        int64 xb, yb;
        if (k == 0) {
          xb = f;
          yb = ve;
        } else if (k == 1) {
          xb = vb;
          yb = f;
        } else if (k == 2) {
          xb = v_i32_ld_tnsr_b(d, bx);
          yb = v_i32_ld_tnsr_b(d, by);
        } else {
          const float64 u = v_f32_ld_tnsr_b(d, rx);
          float64 w = v_f32_ld_tnsr_b(d, ry);
          if (k == 4 || k == 6)
            w = v_f32_nearbyint_b(w, SW_RHNE, 0, 1, 0);
          xb = k < 5 ? *(const int64 *)&u : v_i32_ld_tnsr_b(d, bx);
          yb = *(const int64 *)&w;
        }
        const float64 res = pow_f32(*(const float64 *)&xb, *(const float64 *)&yb);
        if (k == 0)
          v_f32_st_tnsr(c, every_x, res);
        else if (k == 1)
          v_f32_st_tnsr(c, every_y, res);
        else if (k == 2)
          v_f32_st_tnsr(d, bits, res);
        else if (k == 3)
          v_f32_st_tnsr(d, range, res);
        else if (k == 4)
          v_f32_st_tnsr(d, int_y, res);
        else if (k == 5)
          v_f32_st_tnsr(d, bits_range, res);
        else
          v_f32_st_tnsr(d, bits_int_y, res);
      }
    }
  }
}
