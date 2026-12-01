//===-- tpc-random.c - The code of tpc-random.h -------------------*- C -*-===//
//
// The functions that tpc-random.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

// Philox2x32 round multiplier and key increment (Weyl constant).
#define __TPC_PHILOX_M 0xD256D193U
#define __TPC_PHILOX_W 0x9E3779B9U

// One Philox2x32 round on the counter (l, r) with key k:
// (hi, lo) = l * M; l = hi ^ k ^ r; r = lo.
#define __TPC_PHILOX_ROUND(l, r, k)                                            \
  {                                                                            \
    uint128 __p = v_u32_mul_b(l, __TPC_PHILOX_M);                              \
    l = ((k) ^ r) ^ __p.v2;                                                    \
    r = __p.v1;                                                                \
  }

__attribute__((always_inline)) uint64 philox_gen_seed_v64i32(int key, int index) {
  uint64 l = V_LANE_ID_32 + (index << 6);
  uint64 k = l * __TPC_PHILOX_W + key;
  uint64 r = 0;
  for (int i = 0; i < 10; i++) {
    __TPC_PHILOX_ROUND(l, r, k);
    k += __TPC_PHILOX_W;
  }
  return l;
}

__attribute__((always_inline)) uint128 init_philox2x32_v128i32(uint64 seed) {
  uint64 l = 0;
  uint64 r = 1;
  uint64 k = seed;
  for (int i = 1; i <= 7; i++) {
    __TPC_PHILOX_ROUND(l, r, k);
    k += i * __TPC_PHILOX_W;
  }
  uint128 result = {l, r};
  return result;
}

__attribute__((always_inline)) uint128 update_philox2x32_v128i32(uint64 seed, uint64 key_index, uint128 v_ctr_init) {
  uint64 k = key_index * __TPC_PHILOX_W + seed;
  uint64 l = v_ctr_init.v1 + key_index;
  uint64 r = v_u32_sel_less_u32_b(v_ctr_init.v1, l, v_ctr_init.v2,
                                  v_ctr_init.v2 + 1);
  __TPC_PHILOX_ROUND(l, r, k);
  uint128 result = {l, r};
  return result;
}

// The reciprocal of gen_stage1_seed_v64f32: a quadratic first guess on the
// mantissa m in [0.5, 1), two Newton steps r = r * (2 - m * r), then the
// exponent and sign of the input. No special cases for 0, inf or NaN.
static inline float64 __tpc_rnd_reciprocal(float64 x) {
  const uint64 bits = as_uint64(x);
  const float64 m = as_float64((bits & 0x7FFFFFU) | 0x3F000000U);
  const int64 e = (as_int64(x) >> 23) & 0xFF;
  float64 r = v_f32_mac_b(m, 0x1.4afd76p+1f, (float64)-0x1.745d10p+2f);
  r = v_f32_mac_b(m, r, (float64)0x1.0f83d0p+2f);
  const float64 nm = -m;
  r = r * v_f32_mac_b(nm, r, (float64)2.0f);
  r = r * v_f32_mac_b(nm, r, (float64)2.0f);
  const int64 re = (((as_int64(r) >> 23) & 0xFF) - e + 126) & 0xFF;
  return v_f32_form_fp_num_b(as_float64(re), x, r, SW_EXP_IS_NUM);
}

__attribute__((always_inline)) float64 gen_stage1_seed_v64f32(int seed) {
  const int s = seed == 0 ? 1 : seed;
  const float y = ((float)s + (float)((unsigned)(s & 63) * 4531U)) * 30803.0f;
  const uint64 lane = V_LANE_ID_32;
  const float64 x = convert_int64_to_float64(as_int64((lane + 419) * 1277),
                                             SW_RHNE);
  const uint64 rx = as_uint64(__tpc_rnd_reciprocal(x));
  const uint64 ry = as_uint64(__tpc_rnd_reciprocal((float64)y));
  const float64 scale = as_float64((lane << 23) + 0x40000000U);
  return as_float64(rx & (ry | 0xFE000000U)) * 0x1.c04ea4p+0f * scale;
}

// bf16 -> f8_152 with stochastic rounding. The hardware SR conversion flushes
// to 0 an input that rounds to 0 to nearest (below 2^-17 in magnitude); for
// those the conversion rounds instead to the smallest denormal 2^-16 (with the
// input's sign) or to +0, comparing the input in units of 2^-16, scaled to 8,
// 16 or 32 bits, with random bits read from the LFSR. Other inputs (including
// NaN and infinities) get the hardware SR result; _with_clip converts with
// SW_CLIP_FP (finite inputs saturate to the largest f8_152 instead of inf).
// _linear converts in element order (SW_LINEAR); the others use the all-lanes
// element order of CONVERT, as Habana's compiler does.

#define __TPC_H8(x) __builtin_astype((x), minihalf256)

// The 8-bit form: round up when (mantissa | 0x80) >> (110 - exponent) is
// above a random byte. CVT(x, switches) is the conversion: all lanes or
// linear; lin is SW_LINEAR or 0.
#define __TPC_SR_8BITS(CVT, input, sr_switches, lin)                           \
  {                                                                            \
    short256 e;                                                                \
    e.v1 = v_bf16_extract_exp_b(input.v1, SW_BIASED);                          \
    e.v2 = v_bf16_extract_exp_b(input.v2, SW_BIASED);                          \
    ushort256 m;                                                               \
    m.v1 = as_ushort128(input.v1) & 0x7F;                                      \
    m.v2 = as_ushort128(input.v2) & 0x7F;                                      \
    const minihalf256 sr = CVT(input, sr_switches);                            \
    const minihalf256 ne = CVT(input, SW_RHNE);                                \
    const uchar256 rnd = as_uchar256(read_lfsr_b());                           \
    const char256 e8 = convert_short256_to_char256(e, SW_RHNE | (lin));        \
    const uchar256 m8 = convert_ushort256_to_uchar256(m, SW_RHNE | (lin));     \
    const char256 shift = v_i8_sub_b(e8, 110, SW_NEG); /* 110 - e8 */        \
    uchar256 p = 0;                                                            \
    p = v_u8_shr_vb(m8 | 0x80, shift, 0, p, v_i8_cmp_less_b(shift, 8), 0);     \
    const bool256 up = v_u8_cmp_grt_b(p, rnd);                                 \
    const minihalf256 tiny = v_h8_form_fp_num_vb(                              \
        __TPC_H8((uchar256)0), sr, __TPC_H8((uchar256)1), SW_EXP_IS_NUM,       \
        __TPC_H8((uchar256)0), up, 0);                                         \
    return v_h8_mov_vb(sr, 0, tiny,                                            \
                       v_h8_cmp_neq_b(ne, __TPC_H8((uchar256)0)), 0);          \
  }

#define __TPC_CVT_ALL(x, sw) v_convert_bf16_to_h8_all_b(x, sw)
#define __TPC_CVT_LINEAR(x, sw)                                                \
  convert_bfloat256_to_minihalf256(x, (sw) | SW_LINEAR)

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits(bfloat256 input) {
  __TPC_SR_8BITS(__TPC_CVT_ALL, input, SW_SR, 0);
}

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_with_clip(bfloat256 input) {
  __TPC_SR_8BITS(__TPC_CVT_ALL, input, SW_SR | SW_CLIP_FP, 0);
}

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_linear(bfloat256 input) {
  __TPC_SR_8BITS(__TPC_CVT_LINEAR, input, SW_SR, SW_LINEAR);
}

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip(bfloat256 input) {
  __TPC_SR_8BITS(__TPC_CVT_LINEAR, input, SW_SR | SW_CLIP_FP, SW_LINEAR);
}

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_16bits(bfloat256 input) {
  const ushort128 m1 = (as_ushort128(input.v1) & 0x7F) | 0x80;
  const short128 s1 = v_bf16_extract_exp_b(input.v1, SW_BIASED) - 102;
  const ushort128 m2 = (as_ushort128(input.v2) & 0x7F) | 0x80;
  const short128 s2 = v_bf16_extract_exp_b(input.v2, SW_BIASED) - 102;
  const minihalf256 sr = v_convert_bf16_to_h8_all_b(input, SW_SR);
  const minihalf256 ne = v_convert_bf16_to_h8_all_b(input, SW_RHNE);
  const ushort128 rnd = as_ushort128(read_lfsr_b());
  const minihalf256 tiny = v_h8_form_fp_num_b(
      __TPC_H8((uchar256)0), sr, __TPC_H8((uchar256)1), SW_EXP_IS_NUM);
  const ushort128 p1 = v_u16_ash_b(m1, as_char256(s1));
  const ushort128 p2 = v_u16_ash_b(m2, as_char256(s2));
  ushort256 mask;
  mask.v1 = v_u16_mov_vb(0xFF, 0, 0, v_u16_cmp_grt_b(p1, rnd), 0);
  mask.v2 = v_u16_mov_vb(0xFF, 0, 0, v_u16_cmp_grt_b(p2, rnd), 0);
  const uchar256 m8 = convert_ushort256_to_uchar256(mask, SW_RHNE);
  const minihalf256 r = __TPC_H8(m8 & as_uchar256(tiny));
  return v_h8_mov_vb(sr, 0, r, v_h8_cmp_neq_b(ne, __TPC_H8((uchar256)0)), 0);
}

__attribute__((always_inline)) minihalf256 convert_bfloat256_to_minihalf256_stochastic_32bits(bfloat256 input) {
  const ushort128 m1 = (as_ushort128(input.v1) & 0x7F) | 0x80;
  const short128 s1 = v_bf16_extract_exp_b(input.v1, SW_BIASED) - 86;
  const ushort128 m2 = (as_ushort128(input.v2) & 0x7F) | 0x80;
  const short128 s2 = v_bf16_extract_exp_b(input.v2, SW_BIASED) - 86;
  const minihalf256 sr = v_convert_bf16_to_h8_all_b(input, SW_SR);
  const uint64 rnd = as_uint64(read_lfsr_b());
  const uint128 w1 = convert_ushort128_to_uint128(m1, SW_RHNE);
  const int128 t1 = convert_short128_to_int128(s1, SW_RHNE);
  const int128 t2 = convert_short128_to_int128(s2, SW_RHNE);
  const uint128 w2 = convert_ushort128_to_uint128(m2, SW_RHNE);
  const minihalf256 ne = v_convert_bf16_to_h8_all_b(input, SW_RHNE);
  const minihalf256 tiny = v_h8_form_fp_num_b(
      __TPC_H8((uchar256)0), sr, __TPC_H8((uchar256)1), SW_EXP_IS_NUM);
  uint128 mask1, mask2;
  mask1.v1 = v_u32_mov_vb(0xFF, 0, 0,
      v_u32_cmp_grt_b(v_u32_ash_b(w1.v1, as_char256(t1.v1)), rnd), 0);
  mask1.v2 = v_u32_mov_vb(0xFF, 0, 0,
      v_u32_cmp_grt_b(v_u32_ash_b(w1.v2, as_char256(t1.v2)), rnd), 0);
  mask2.v1 = v_u32_mov_vb(0xFF, 0, 0,
      v_u32_cmp_grt_b(v_u32_ash_b(w2.v1, as_char256(t2.v1)), rnd), 0);
  mask2.v2 = v_u32_mov_vb(0xFF, 0, 0,
      v_u32_cmp_grt_b(v_u32_ash_b(w2.v2, as_char256(t2.v2)), rnd), 0);
  ushort256 mask;
  mask.v1 = convert_uint128_to_ushort128(mask1, SW_RHNE);
  mask.v2 = convert_uint128_to_ushort128(mask2, SW_RHNE);
  const uchar256 m8 = convert_ushort256_to_uchar256(mask, SW_RHNE);
  const minihalf256 r = __TPC_H8(m8 & as_uchar256(tiny));
  return v_h8_mov_vb(sr, 0, r, v_h8_cmp_neq_b(ne, __TPC_H8((uchar256)0)), 0);
}

#undef __TPC_SR_8BITS
#undef __TPC_CVT_ALL
#undef __TPC_CVT_LINEAR
#undef __TPC_H8
#undef __TPC_PHILOX_ROUND
#undef __TPC_PHILOX_M
#undef __TPC_PHILOX_W

