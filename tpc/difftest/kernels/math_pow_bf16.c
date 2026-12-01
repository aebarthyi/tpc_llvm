// pow_bf16(x, y) on every bf16 bit pattern of x against 32 special values
// of y (zeros, +-1, +-2, +-0.5, small integers, infinities, NaNs,
// denormals, the largest values; lane l of index j has special
// (l + j) mod 32), every pattern of y against 32 special values of x,
// random bit patterns of both, random x in -10..10 with
// random y in -10..10, the same with y rounded to an integer, and
// random bit patterns of x with both kinds of y.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128 256
// DIFFTEST: in  u16 128 256
// DIFFTEST: in  bf16 128 256 range=-10,10
// DIFFTEST: in  bf16 128 256 range=-10,10
// DIFFTEST: out bf16 128 512 32
// DIFFTEST: out bf16 128 512 32
// DIFFTEST: out bf16 128 256
// DIFFTEST: out bf16 128 256
// DIFFTEST: out bf16 128 256
// DIFFTEST: out bf16 128 256
// DIFFTEST: out bf16 128 256
// DIFFTEST: index-space 512 32

void main(tensor bx, tensor by, tensor rx, tensor ry,
          tensor every_x, tensor every_y, tensor bits, tensor range, tensor int_y,
          tensor bits_range, tensor bits_int_y) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const ushort128 lane = read_lane_id_2b_b();
  int5 c = 0;
  for (int j = start[1]; j < end[1]; j++) {
    c[2] = j;
    const short128 idx = v_i16_and_b(as_short128(lane) + (short)j, 31, 0, 0, 1, 0);
    short128 vb = (short)0xc0e0;
    vb = v_i16_sel_eq_i16_b(idx, 30, (short)0x3dcd, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 29, (short)0x007f, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 28, (short)0xbfc0, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 27, (short)0x3fc0, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 26, (short)0xc2c8, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 25, (short)0x42c8, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 24, (short)0x3a83, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 23, (short)0x402e, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 22, (short)0x3f80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 21, (short)0x3f80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 20, (short)0x0080, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 19, (short)0xff7f, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 18, (short)0x7f7f, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 17, (short)0x8001, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 16, (short)0x0001, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 15, (short)0xffc1, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 14, (short)0x7fc0, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 13, (short)0xff80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 12, (short)0x7f80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 11, (short)0xc120, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 10, (short)0x4120, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 9, (short)0xc040, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 8, (short)0x4040, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 7, (short)0xbf00, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 6, (short)0x3f00, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 5, (short)0xc000, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 4, (short)0x4000, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 3, (short)0xbf80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 2, (short)0x3f80, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 1, (short)0x8000, vb, 0, 0, 1, 0);
    vb = v_i16_sel_eq_i16_b(idx, 0, (short)0x0000, vb, 0, 0, 1, 0);
    short128 ve = (short)0xc170;
    ve = v_i16_sel_eq_i16_b(idx, 30, (short)0x4b80, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 29, (short)0x4180, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 28, (short)0x40e0, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 27, (short)0x3eab, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 26, (short)0x3dcd, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 25, (short)0x3a83, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 24, (short)0xc315, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 23, (short)0xc2fc, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 22, (short)0x4300, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 21, (short)0x42fe, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 20, (short)0xff7f, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 19, (short)0x7f7f, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 18, (short)0x0001, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 17, (short)0xffc1, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 16, (short)0x7fc0, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 15, (short)0xff80, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 14, (short)0x7f80, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 13, (short)0xc120, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 12, (short)0x4120, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 11, (short)0xbfc0, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 10, (short)0x3fc0, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 9, (short)0xc040, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 8, (short)0x4040, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 7, (short)0xbf00, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 6, (short)0x3f00, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 5, (short)0xc000, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 4, (short)0x4000, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 3, (short)0xbf80, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 2, (short)0x3f80, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 1, (short)0x8000, ve, 0, 0, 1, 0);
    ve = v_i16_sel_eq_i16_b(idx, 0, (short)0x0000, ve, 0, 0, 1, 0);
    for (int r = start[0]; r < end[0]; r++) {
      c[1] = r;
      const ushort128 all = v_u16_add_b(lane, (unsigned short)(r * 128), 0, 0, 1, 0);
      int5 d = 0;
      d[1] = r;
      // One call site for every case, so that -O0 code fits in vector memory.
      const int cases = j == 0 && r < 256 ? 7 : 2;
      for (int k = 0; k < cases; k++) {
        short128 xb, yb;
        if (k == 0) {
          xb = as_short128(all);
          yb = ve;
        } else if (k == 1) {
          xb = vb;
          yb = as_short128(all);
        } else if (k == 2) {
          xb = v_i16_ld_tnsr_b(d, bx);
          yb = v_i16_ld_tnsr_b(d, by);
        } else {
          const bfloat128 u = v_bf16_ld_tnsr_b(d, rx);
          bfloat128 w = v_bf16_ld_tnsr_b(d, ry);
          if (k == 4 || k == 6)
            w = v_bf16_nearbyint_b(w, SW_RHNE, 0, 1, 0);
          xb = k < 5 ? *(const short128 *)&u : v_i16_ld_tnsr_b(d, bx);
          yb = *(const short128 *)&w;
        }
        const bfloat128 res = pow_bf16(*(const bfloat128 *)&xb, *(const bfloat128 *)&yb);
        if (k == 0)
          v_bf16_st_tnsr(c, every_x, res);
        else if (k == 1)
          v_bf16_st_tnsr(c, every_y, res);
        else if (k == 2)
          v_bf16_st_tnsr(d, bits, res);
        else if (k == 3)
          v_bf16_st_tnsr(d, range, res);
        else if (k == 4)
          v_bf16_st_tnsr(d, int_y, res);
        else if (k == 5)
          v_bf16_st_tnsr(d, bits_range, res);
        else
          v_bf16_st_tnsr(d, bits_int_y, res);
      }
    }
  }
}
