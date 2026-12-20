// A linear conversion to narrower elements with a scalar predicate is the income
// where the predicate is false. It takes several instructions, and the fork
// predicated each of them without passing the income on, so the result was
// garbage.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 4
// DIFFTEST: in  u8 256 4
// DIFFTEST: out bf16 128 4
// DIFFTEST: index-space 1

void main(tensor in, tensor key, tensor out) {
  for (int r = 0; r < 4; r++) {
    int5 c = {0, r, 0, 0, 0};
    uchar256 x = v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key);
    float128 w;
    w.v1 = convert_int64_to_float64(*(int64 *)&x & 0xffff, 0);
    w.v2 = w.v1 * 0.25f;
    v_bf16_st_tnsr(c, out,
                   v_convert_f32_to_bf16_all_b(w, SW_LINEAR, (bfloat128)3.0bf,
                                               (r & 1) == 0, 1));
  }
}
