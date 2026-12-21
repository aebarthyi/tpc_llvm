// Linear conversions to wider elements with one vector of the result used:
// only its elements are unpacked and converted. The unsigned ones have no
// convert after the unpack, so their high bits must be cleared.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 4
// DIFFTEST: in  u8 256 4
// DIFFTEST: out u16 128 4
// DIFFTEST: out i16 128 4
// DIFFTEST: out u32 64 4
// DIFFTEST: out i32 64 4
// DIFFTEST: out f32 64 4
// DIFFTEST: out f32 64 4
// DIFFTEST: out f32 64 4
// DIFFTEST: index-space 1

void main(tensor in, tensor key, tensor ou16, tensor oi16, tensor ou32,
          tensor oi32, tensor of32, tensor obf, tensor ou0) {
  for (int r = 0; r < 4; r++) {
    int5 c = {0, r, 0, 0, 0};
    uchar256 x = v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key);
    v_u16_st_tnsr(c, ou16, convert_uchar256_to_ushort256(x, SW_LINEAR).v1);
    v_i16_st_tnsr(c, oi16,
                  convert_char256_to_short256(*(char256 *)&x, SW_LINEAR).v2);
    v_u32_st_tnsr(c, ou32, convert_uchar256_to_uint256(x, SW_LINEAR).v2);
    v_i32_st_tnsr(c, oi32,
                  convert_char256_to_int256(*(char256 *)&x, SW_LINEAR).v3);
    v_f32_st_tnsr(
        c, of32,
        convert_minifloat256_to_float256(*(minifloat256 *)&x, SW_LINEAR).v4);
    v_f32_st_tnsr(
        c, obf,
        convert_bfloat128_to_float128(*(bfloat128 *)&x, SW_LINEAR).v2);
    v_f32_st_tnsr(c, ou0,
                  convert_minifloat256_to_float256(*(minifloat256 *)&x,
                                                   SW_LINEAR)
                      .v1);
  }
}
