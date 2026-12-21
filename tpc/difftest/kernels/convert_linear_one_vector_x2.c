// Linear conversions to elements twice as wide with one vector of the result
// used, each half of each kind, in a loop: one MOV_DUAL_GROUP and one SHUFFLE,
// whose control is made before the loop.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 8
// DIFFTEST: in  u8 256 8
// DIFFTEST: out u16 256 8
// DIFFTEST: out i16 256 8
// DIFFTEST: out u16 256 8
// DIFFTEST: out u32 128 8
// DIFFTEST: out i32 128 8
// DIFFTEST: out f32 128 8
// DIFFTEST: index-space 1 8

void main(tensor in, tensor key, tensor ou16, tensor oi16, tensor obf,
          tensor ou32, tensor oi32, tensor of32) {
  const int5 b = get_index_space_offset(), e = b + get_index_space_size();
  for (int r = b[1]; r < e[1]; r++) {
    int5 c = {0, r, 0, 0, 0};
    const uchar256 x = v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key);
    const char256 i8 = *(char256 *)&x;
    const minifloat256 f8 = *(minifloat256 *)&x;
    const ushort128 u16 = *(ushort128 *)&x;
    const short128 i16 = *(short128 *)&x;
    const bfloat128 bf = *(bfloat128 *)&x;
#define LOWER(T, S, V) convert_##S##_to_##T(V, SW_LINEAR).v1
#define UPPER(T, S, V) convert_##S##_to_##T(V, SW_LINEAR).v2
    v_u16_st_tnsr(c, ou16, LOWER(ushort256, uchar256, x));
    v_i16_st_tnsr(c, oi16, LOWER(short256, char256, i8));
    v_bf16_st_tnsr(c, obf, LOWER(bfloat256, minifloat256, f8));
    v_u32_st_tnsr(c, ou32, LOWER(uint128, ushort128, u16));
    v_i32_st_tnsr(c, oi32, LOWER(int128, short128, i16));
    v_f32_st_tnsr(c, of32, LOWER(float128, bfloat128, bf));
    c[0] = 128;
    const uchar256 y = x + 77;
    const char256 j8 = *(char256 *)&y;
    const minifloat256 g8 = *(minifloat256 *)&y;
    v_u16_st_tnsr(c, ou16, UPPER(ushort256, uchar256, y));
    v_i16_st_tnsr(c, oi16, UPPER(short256, char256, j8));
    v_bf16_st_tnsr(c, obf, UPPER(bfloat256, minifloat256, g8));
    c[0] = 64;
    const ushort128 v16 = *(ushort128 *)&y;
    const short128 j16 = *(short128 *)&y;
    const bfloat128 bg = *(bfloat128 *)&y;
    v_u32_st_tnsr(c, ou32, UPPER(uint128, ushort128, v16));
    v_i32_st_tnsr(c, oi32, UPPER(int128, short128, j16));
    v_f32_st_tnsr(c, of32, UPPER(float128, bfloat128, bg));
  }
}
