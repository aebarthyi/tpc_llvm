// Linear conversions to wider elements of vectors the kernel computed, so that
// they do not fold into the load, with every vector of the result used: the
// source is put in order with moves, then one convert widens all its lanes.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 4
// DIFFTEST: in  u8 256 4
// DIFFTEST: out u16 128 2 4
// DIFFTEST: out i32 64 4 4
// DIFFTEST: out f32 64 4 4
// DIFFTEST: out f32 64 2 4
// DIFFTEST: out u32 64 2 4
// DIFFTEST: index-space 1

void main(tensor in, tensor key, tensor o16, tensor oi32, tensor of32,
          tensor obf, tensor ou32) {
  for (int r = 0; r < 4; r++) {
    int5 c = {0, r, 0, 0, 0};
    uchar256 x = v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key);
    ushort256 a = convert_uchar256_to_ushort256(x, SW_LINEAR);
    int256 b = convert_char256_to_int256(*(char256 *)&x, SW_LINEAR);
    float256 f = convert_minifloat256_to_float256(*(minifloat256 *)&x, SW_LINEAR);
    float128 g = convert_bfloat128_to_float128(*(bfloat128 *)&x, SW_LINEAR);
    uint128 u = convert_ushort128_to_uint128(*(ushort128 *)&x, SW_LINEAR);
    int5 o = {0, 0, r, 0, 0};
    v_u16_st_tnsr(o, o16, a.v1);
    v_i32_st_tnsr(o, oi32, b.v1);
    v_f32_st_tnsr(o, of32, f.v1);
    v_f32_st_tnsr(o, obf, g.v1);
    v_u32_st_tnsr(o, ou32, u.v1);
    o[1] = 1;
    v_u16_st_tnsr(o, o16, a.v2);
    v_i32_st_tnsr(o, oi32, b.v2);
    v_f32_st_tnsr(o, of32, f.v2);
    v_f32_st_tnsr(o, obf, g.v2);
    v_u32_st_tnsr(o, ou32, u.v2);
    o[1] = 2;
    v_i32_st_tnsr(o, oi32, b.v3);
    v_f32_st_tnsr(o, of32, f.v3);
    o[1] = 3;
    v_i32_st_tnsr(o, oi32, b.v4);
    v_f32_st_tnsr(o, of32, f.v4);
  }
}
