// v_u8_/v_i8_/v_f8_/v_h8_lookup_1c, which the fork lacked: an 8-bit LOOKUP_1C
// is BV8_0 then BV8_1 into the same register whatever data type the switches
// give, as in Habana's compiler (on gaudi3 each half is part 1 then part 2).
//
// DIFFTEST: arch gaudi2 gaudi3
// DIFFTEST: in  u8 256
// DIFFTEST: in  u8 256
// DIFFTEST: in  f8_143 256
// DIFFTEST: in  f8_152 256
// DIFFTEST: out u8 256
// DIFFTEST: out i8 256
// DIFFTEST: out f8_143 256
// DIFFTEST: out f8_152 256
// DIFFTEST: out u8 256

void main(tensor a, tensor b, tensor f, tensor h, tensor o0, tensor o1,
          tensor o2, tensor o3, tensor o4) {
  int5 c = 0;
  const uchar256 x = v_u8_ld_tnsr_b(c, a);
  const uchar256 inc = v_u8_ld_tnsr_b(c, b);
  v_u8_st_tnsr(c, o0, v_u8_lookup_1c(x, 456, 0, inc));
  v_i8_st_tnsr(c, o1, v_i8_lookup_1c(x, 456, SW_BV8_1, v_i8_ld_tnsr_b(c, b)));
  v_f8_st_tnsr(c, o2, v_f8_lookup_1c(x, 456, SW_BV8_0, v_f8_ld_tnsr_b(c, f)));
  v_h8_st_tnsr(c, o3, v_h8_lookup_1c(x, 456, SW_BV16, v_h8_ld_tnsr_b(c, h)));
  v_u8_st_tnsr(c, o4, v_u8_lookup_1c(x, 456, SW_BV8_0 | SW_UPPER_HALF, inc));
}
