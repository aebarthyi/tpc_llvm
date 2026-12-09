// v_u8_/v_i8_/v_f8_/v_h8_lookup_2c (GitHub issue #7), which the fork lacked:
// an 8-bit LOOKUP_2C is BV8_0 then BV8_1 into the same register pair
// whatever data type the switches give, as in Habana's compiler (on gaudi3
// each half is part 1 then part 2). Both halves of each result are stored.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256
// DIFFTEST: in  u8 256
// DIFFTEST: out u8 256 2
// DIFFTEST: out i8 256 2
// DIFFTEST: out f8_143 256 2
// DIFFTEST: out f8_152 256 2
// DIFFTEST: out u8 256 2
// DIFFTEST: index-space 1 1 1

void main(tensor a, tensor b, tensor o0, tensor o1, tensor o2, tensor o3,
          tensor o4) {
  int5 c = 0, d = {0, 1, 0, 0, 0};
  const uchar256 x = v_u8_ld_tnsr_b(c, a);
  const uchar256 inc = v_u8_ld_tnsr_b(c, b);
  uchar512 r0 = v_u8_lookup_2c(x, 456, 0, (uchar512){inc, inc});
  v_u8_st_tnsr(c, o0, r0.v1);
  v_u8_st_tnsr(d, o0, r0.v2);
  char512 r1 = v_i8_lookup_2c(x, 456, SW_BV8_1, (char512){0});
  v_i8_st_tnsr(c, o1, r1.v1);
  v_i8_st_tnsr(d, o1, r1.v2);
  minifloat512 r2 = v_f8_lookup_2c(x, 456, SW_BV8_0, (minifloat512){0});
  v_f8_st_tnsr(c, o2, r2.v1);
  v_f8_st_tnsr(d, o2, r2.v2);
  minihalf512 r3 = v_h8_lookup_2c(x, 456, SW_BV16, (minihalf512){0});
  v_h8_st_tnsr(c, o3, r3.v1);
  v_h8_st_tnsr(d, o3, r3.v2);
  uchar512 r4 = v_u8_lookup_2c(x, 456, SW_UPPER_HALF, (uchar512){inc, inc});
  v_u8_st_tnsr(c, o4, r4.v1);
  v_u8_st_tnsr(d, o4, r4.v2);
}
