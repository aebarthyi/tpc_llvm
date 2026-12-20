// A linear conversion to wider elements with a scalar predicate is the income
// where the predicate is false. It takes several instructions, and the fork
// predicated each of them without passing the income on, so the result was
// garbage.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 4
// DIFFTEST: in  u8 256 4
// DIFFTEST: out i16 128 2 4
// DIFFTEST: index-space 1

void main(tensor in, tensor key, tensor out) {
  for (int r = 0; r < 4; r++) {
    int5 c = {0, r, 0, 0, 0};
    uchar256 x = v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key);
    short256 income;
    income.v1 = 11;
    income.v2 = 12;
    short256 s = v_convert_i8_to_i16_all_b(*(char256 *)&x, SW_LINEAR, income,
                                           (r & 1) == 0, 0);
    int5 o = {0, 0, r, 0, 0};
    v_i16_st_tnsr(o, out, s.v1);
    o[1] = 1;
    v_i16_st_tnsr(o, out, s.v2);
  }
}
