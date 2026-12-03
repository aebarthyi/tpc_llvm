// s_convert_i8_to_f16 and s_convert_i8_to_bf16 converted a negative byte as
// unsigned (the header declared a uint8_t source, so the instruction got the
// UINT8 data type); s_convert_u8_to_f16 asserted in the front end.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i8 16 range=-128,127
// DIFFTEST: out f16 16 2 1
// DIFFTEST: out bf16 16 1 1
// DIFFTEST: index-space 1 1 1
void main(tensor in, tensor out, tensor out_bf) {
  int5 c = 0;
  for (int i = 0; i < 16; i++) {
    c[0] = i;
    c[1] = 0;
    char x = s_i8_ld_g(gen_addr(c, in));
    s_f16_st_g(gen_addr(c, out), s_convert_i8_to_f16(x));
    s_bf16_st_g(gen_addr(c, out_bf), s_convert_i8_to_bf16(x));
    c[1] = 1;
    s_f16_st_g(gen_addr(c, out), s_convert_u8_to_f16((unsigned char)x));
  }
}
