// v_*_ld_tnsr_partial_mod_b/_vb and v_*_ld_tnsr_partial_direct_mod_b/_vb
// (GitHub issue #7), which the fork lacked: a partial tensor load whose size
// and offset come in one value that need not be a constant (Habana moves it
// to LD_PARTIAL_REG). That value is what the constant forms move there in
// both compilers: offset << 8 | size, and size << 8 | offset for the direct
// forms.
//  - out_f rows 0-3: rows 0-3 of f loaded with the scalars m0..m3 as that
//    value, the other lanes -1; rows 4-5: rows 0 and 1 with the constant pairs
//    (size 3, offset 5) and (size 10, offset 2) of v_f32_ld_tnsr_partial_b;
//    row 6: row 2 with m2 under the vector predicate "element > 0"; row 7:
//    row 3 through the direct form with m1.
//  - out_h rows 0-1: bf16 rows 0 and 1, the mod form with m0, then the direct
//    form with m3.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 4
// DIFFTEST: in  bf16 128 2
// DIFFTEST: out f32 64 8
// DIFFTEST: out bf16 128 2
// DIFFTEST: scalar i32 0x0503
// DIFFTEST: scalar i32 0x020a
// DIFFTEST: scalar i32 0x0000
// DIFFTEST: scalar i32 0x1027
// DIFFTEST: index-space 1 1 1

void main(tensor f, tensor h, tensor out_f, tensor out_h, int m0, int m1,
          int m2, int m3) {
  int5 c = 0;
  const float64 minus1 = -1.0f;
  const int m[4] = {m0, m1, m2, m3};
  for (int i = 0; i < 4; i++) {
    c[1] = i;
    v_f32_st_tnsr(c, out_f, v_f32_ld_tnsr_partial_mod_b(c, f, m[i], 0, minus1));
  }
  c[1] = 0;
  float64 r4 = v_f32_ld_tnsr_partial_b(c, f, 3, 5, 0, minus1);
  c[1] = 1;
  float64 r5 = v_f32_ld_tnsr_partial_b(c, f, 10, 2, 0, minus1);
  c[1] = 4;
  v_f32_st_tnsr(c, out_f, r4);
  c[1] = 5;
  v_f32_st_tnsr(c, out_f, r5);
  c[1] = 2;
  float64 x2 = v_f32_ld_tnsr_b(c, f);
  float64 r6 = v_f32_ld_tnsr_partial_mod_vb(c, f, m2, 0, minus1,
                                            v_f32_cmp_grt_b(x2, 0.0f), 0);
  c[1] = 6;
  v_f32_st_tnsr(c, out_f, r6);
  // Row 3 of f: 3 rows of 64 floats after the base address.
  const unsigned lo = get_tensor_base_addr_low(0);
  const unsigned hi = get_tensor_base_addr_high(0);
  float64 r7 = v_f32_ld_tnsr_partial_direct_mod_b(lo + 3 * 256, hi, m1, 0, minus1);
  c[1] = 7;
  v_f32_st_tnsr(c, out_f, r7);

  c = 0;
  const bfloat128 hm1 = -1.0;
  v_bf16_st_tnsr(c, out_h, v_bf16_ld_tnsr_partial_mod_b(c, h, m0, 0, hm1));
  const unsigned hlo = get_tensor_base_addr_low(1);
  const unsigned hhi = get_tensor_base_addr_high(1);
  c[1] = 1;
  v_bf16_st_tnsr(c, out_h,
                 v_bf16_ld_tnsr_partial_direct_mod_b(hlo + 256, hhi, m3, 0, hm1));
}
