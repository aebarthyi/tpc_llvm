//===-- tpc-math.c - The code of tpc-math.h -----------------------*- C -*-===//
//
// The functions that tpc-math.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

// A bf16 or half constant from its bits.
#define __TPC_BF16(b) as_bf16((unsigned short)(b))
#define __TPC_HALF(b) as_half((unsigned short)(b))

// RESULT = c0 + (c1 + c2 * d) * d, the coefficients of the LUT interval of x
// and d = x - the interval start. T is the element type (f32, bf16, f16), V
// the vector type, I the interval vector type. SHIFT and VARIANT (an
// e_func_variant) select the interval, FID2 and FID0 are the function ids of
// the C1/C2 and C0 parts, BV the lookup data type.
#define __TPC_MATH_POLY2(T, V, I, x, SHIFT, VARIANT, FID2, FID0, BV, RESULT)  \
  {                                                                            \
    I##_##V##_pair_t __e = v_##T##_get_lut_entry_and_interval_start_b(         \
        x, SHIFT, (VARIANT) << 13);                                            \
    const V __d = x - __e.v2;                                                  \
    V##_pair_t __c = v_##T##_lookup_2c(__e.v1, FID2, BV, (V##_pair_t){0});     \
    RESULT = v_##T##_lookup_1c(__e.v1, FID0, BV, x);                           \
    __c.v1 = v_##T##_mac_b(__c.v2, __d, __c.v1);                               \
    RESULT = v_##T##_mac_b(__c.v1, __d, RESULT);                               \
  }

#define __TPC_MATH_POLY2_F32(x, SHIFT, VARIANT, FID, RESULT)                  \
  __TPC_MATH_POLY2(f32, float64, uint64, x, SHIFT, VARIANT, FID, FID, SW_BV32, \
                   RESULT)
#define __TPC_MATH_POLY2_F16(x, SHIFT, VARIANT, FID2, FID0, RESULT)           \
  __TPC_MATH_POLY2(f16, half128, ushort128, x, SHIFT, VARIANT, FID2, FID0,     \
                   SW_BV16, RESULT)
#define __TPC_MATH_POLY2_BF16(x, SHIFT, VARIANT, FID2, FID0, RESULT)          \
  __TPC_MATH_POLY2(bf16, bfloat128, ushort128, x, SHIFT, VARIANT, FID2, FID0,  \
                   SW_BV16, RESULT)

//////////////////////////////// RECIPROCAL ////////////////////////////////

__attribute__((always_inline)) float64 reciprocal_f32(float64 input) {
  float64 m = v_f32_form_fp_num_ie_b(0, input, input,
                                     SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM);
  float64 result;
  __TPC_MATH_POLY2_F32(m, 16, e_func_variant_default, e_fp32_rcp, result)
  result = v_f32_form_fp_num_b(input, input, result, SW_POST_RECIP);
  const float64 cls = v_f32_fclass_b(input);
  return v_f32_calc_fp_special_b(cls, cls, SW_RECIP, result);
}

__attribute__((always_inline)) bfloat128 reciprocal_bf16(bfloat128 input) {
  const ushort128 bits = as_ushort128(input);
  bfloat128 result = v_bf16_lookup_1c(bits & 0x7f, e_bf16_rcp_m7_c0, SW_BV16, 0);
  result = v_bf16_form_fp_num_b(input, input, result, SW_POST_RECIP);
  result = v_bf16_sel_grt_u16_b(bits & 0x7fff, 0x7e80, 0, result);
  const bfloat128 cls = v_bf16_fclass_b(input);
  return v_bf16_calc_fp_special_b(cls, cls, SW_RECIP, result);
}

__attribute__((always_inline)) half128 reciprocal_f16(half128 input) {
  const half128 m = v_f16_form_fp_num_b(1.0, 1.0, input);
  half128 result;
  __TPC_MATH_POLY2_F16(m, 7, e_func_variant_default, e_f16_rcp_poly_m3_c2c1,
                       e_f16_rcp_poly_m3_c0, result)
  result = v_f16_form_fp_num_b(input, input, result, SW_POST_RECIP);
  const half128 cls = v_f16_fclass_b(input);
  return v_f16_calc_fp_special_b(cls, cls, SW_RECIP, result);
}

// 1/x = 2^-e * 1/m with 1/m from a quadratic in the mantissa m in [1, 2) and
// one Newton step. No special values: the exponent of the result is
// 0xfe - the exponent of x, wrapped, and the sign is always +.
#define __TPC_MATH_CUSTOM_FAST_RECIP(T, V, I, input, C0, C1, C2, MAGIC)       \
  const V m = v_##T##_form_fp_num_ie_b(0, 0, input, SW_ADD_BIAS |              \
                                       SW_FORCE_SIGN0 | SW_EXP_IS_NUM);        \
  const V scale = v_##T##_form_fp_num_b(as_##V(MAGIC - as_##I(input)), 0, 0,   \
                                        SW_FORCE_SIGN0);                       \
  V q = v_##T##_mac_b(m, C2, C1);                                              \
  q = v_##T##_mac_b(q, q, C0);                                                 \
  const V y = v_##T##_mac_b(m, -1.0, 3.0);                                     \
  return v_##T##_mac_b(v_##T##_mac_b(y, scale, 0), q, 0);

__attribute__((always_inline)) float64 custom_fast_reciprocal_f32(float64 input) {
  __TPC_MATH_CUSTOM_FAST_RECIP(f32, float64, int64, input, as_float(0x3f632f40),
                               as_float(0xbf80d4fe), as_float(0x3f2bc6a8),
                               (int)0xfeffffff)
}

__attribute__((always_inline)) bfloat128 custom_fast_reciprocal_bf16(bfloat128 input) {
  __TPC_MATH_CUSTOM_FAST_RECIP(bf16, bfloat128, short128, input,
                               __TPC_BF16(0x3f63), __TPC_BF16(0xbf81), __TPC_BF16(0x3f2c),
                               (short)0xfeff)
}

__attribute__((always_inline)) float64 positive_reciprocal_fast_f32(float64 input) {
  float64 y = as_float64(v_i32_sub_b(v_i32_shr_b(as_int64(input), 1), 0x5f3759df, SW_NEG));
  y = y * y;
  return v_f32_mac_b(input, y, 2.0f, SW_NEG) * y;
}

__attribute__((always_inline)) float64 positive_reciprocal_accurate_f32(float64 input) {
  float64 y = as_float64(v_i32_sub_b(as_int64(input), 0x7eeedc9b, SW_NEG));
  y = y * v_f32_mac_b(input, y, 2.0f, SW_NEG);
  y = y * v_f32_mac_b(input, y, 2.0f, SW_NEG);
  y = y * v_f32_mac_b(input, y, 2.0f, SW_NEG);
  y = v_f32_mac_b(y, v_f32_mac_b(input, y, 1.0f, SW_NEG), y);
  y = v_f32_sel_grt_f32_b(input, as_float(0x7e800000), 0.0f, y);
  return v_f32_sel_eq_f32_b(input, 0.0f, as_float(0x7f800000), y);
}

// Cephes: 1/m for the mantissa m in [0.5, 1) from a quadratic and two Newton
// steps, the exponent 0x7e - e (8 bits, wrapped), the sign of x.
#define __TPC_MATH_RECIP_CEPHES(input, RESULT)                                 \
  {                                                                            \
    const int64 bits = as_int64(input);                                        \
    const float64 m = as_float64((bits & 0x7fffff) | 0x3f000000);              \
    const float64 neg_m = as_float64(as_int64(m) ^ 0x80000000);                \
    float64 y = v_f32_mac_b(m, as_float(0x40257ebb), as_float(0xc0ba2e88));    \
    y = v_f32_mac_b(m, y, as_float(0x4087c1e8));                               \
    y = y * v_f32_mac_b(neg_m, y, 2.0f);                                       \
    y = v_f32_mac_b(neg_m, y, 2.0f) * y;                                       \
    const int64 e = ((((as_int64(y) >> 23) & 0xff) - ((bits >> 23) & 0xff)) + \
                     0x7e) & 0xff;                                             \
    RESULT = v_f32_form_fp_num_b(as_float64(e), input, y, SW_EXP_IS_NUM);      \
  }

__attribute__((always_inline)) float64 reciprocal_cephes_fast_f32(float64 input) {
  float64 result;
  __TPC_MATH_RECIP_CEPHES(input, result)
  return result;
}

__attribute__((always_inline)) float64 reciprocal_cephes_f32(float64 input) {
  const float64 cls = v_f32_fclass_b(input);
  const float64 abs_x = v_f32_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  float64 result;
  __TPC_MATH_RECIP_CEPHES(input, result)
  result = v_f32_calc_fp_special_b(cls, cls, SW_RECIP, result);
  return v_f32_sel_geq_f32_b(abs_x, as_float(0x7f7fffff), 0.0f, result);
}

//////////////////////////////// SQRT / RSQRT //////////////////////////////

// sqrt and rsqrt with form_fp_num's special_func modes and CALC_FP_SPECIAL:
// sqrt(+-0) = +-0, rsqrt(+-0) = +-inf, NaN for x < 0 and NaN, and a positive
// denormal counts as +0. v_sqrt_f32 and v_rsqrt_f32 instead compute the
// denormals and give -0 and -inf for +0.
#define __TPC_MATH_SQRT_RSQRT_F32(input, SHIFT, FID, POST, RESULT)            \
  {                                                                            \
    const float64 m = v_f32_form_fp_num_b(input, input, input,                 \
                                          SW_PRE_SQRT_RSQRT);                  \
    __TPC_MATH_POLY2_F32(m, SHIFT, e_func_variant_sqrt_rsqrt, FID, RESULT)     \
    RESULT = v_f32_form_fp_num_b(input, RESULT, RESULT, POST);                 \
  }

__attribute__((always_inline)) float64 sqrt_f32(float64 input) {
  float64 result;
  __TPC_MATH_SQRT_RSQRT_F32(input, 17, e_fp32_sqrt, SW_POST_SQRT, result)
  const float64 cls = v_f32_fclass_b(input);
  return v_f32_calc_fp_special_b(cls, cls, SW_SQRT, result);
}

__attribute__((always_inline)) float64 rsqrt_f32(float64 input) {
  float64 result;
  __TPC_MATH_SQRT_RSQRT_F32(input, 16, e_fp32_rsqrt, SW_POST_RSQRT, result)
  const float64 cls = v_f32_fclass_b(input);
  return v_f32_calc_fp_special_b(cls, cls, SW_RSQRT, result);
}

__attribute__((always_inline)) float64 rsqrt_fast_f32(float64 input) {
  float64 result;
  __TPC_MATH_SQRT_RSQRT_F32(input, 16, e_fp32_rsqrt, SW_POST_RSQRT, result)
  return result;
}

__attribute__((always_inline)) float64 rsqrt_quake_f32(float64 input) {
  const float64 half_x = input * -0.5f;
  float64 y = as_float64(v_i32_sub_b(v_i32_shr_b(as_int64(input), 1), 0x5f3759df, SW_NEG));
  y = v_f32_mac_b(y, v_f32_mac_b(half_x, y * y, 0.5f), y);
  y = v_f32_mac_b(y, v_f32_mac_b(half_x, y * y, 0.5f), y);
  y = v_f32_mac_b(y, v_f32_mac_b(half_x, y * y, 0.5f), y);
  return y;
}

__attribute__((always_inline)) bfloat128 sqrt_bf16(bfloat128 input) {
  const short128 e = v_bf16_extract_exp_b(input);
  const bfloat128 cls = v_bf16_fclass_b(input);
  const bfloat128 m = v_bf16_form_fp_num_b(as_bfloat128(e & 1), input, input,
                                           SW_ADD_BIAS | SW_EXP_IS_NUM);
  const ushort128_bfloat128_pair_t entry =
      v_bf16_get_lut_entry_and_interval_start_b(m, 1, e_func_variant_sqrt_rsqrt << 13);
  const bfloat128 r = v_bf16_lookup_1c(entry.v1, e_bf16_sqrt_scalar_m6, SW_BV16, 0);
  const short128 re = v_bf16_extract_exp_b(r, SW_BIASED) +
                      as_short128(as_ushort128(e) >> 1);
  bfloat128 result = v_bf16_form_fp_num_b(as_bfloat128(re), r, r,
                                          SW_FORCE_SIGN0 | SW_EXP_IS_NUM);
  return v_bf16_calc_fp_special_b(cls, cls, SW_SQRT, result);
}

__attribute__((always_inline)) bfloat128 rsqrt_bf16(bfloat128 input) {
  const short128 e = v_bf16_extract_exp_b(input);
  const bfloat128 cls = v_bf16_fclass_b(input);
  const bfloat128 m = v_bf16_form_fp_num_b(as_bfloat128(e & 1), input, input,
                                           SW_ADD_BIAS | SW_EXP_IS_NUM);
  const ushort128_bfloat128_pair_t entry =
      v_bf16_get_lut_entry_and_interval_start_b(m, 4, e_func_variant_sqrt_rsqrt << 13);
  bfloat128_pair_t c = v_bf16_lookup_2c(entry.v1, e_bf16_rsqrt, SW_BV16,
                                        (bfloat128_pair_t){0});
  bfloat128 r = v_bf16_mac_b(c.v2, m - entry.v2, c.v1);
  const short128 re = v_bf16_extract_exp_b(r, SW_BIASED) -
                      as_short128(as_ushort128(e) >> 1);
  bfloat128 result = v_bf16_form_fp_num_b(as_bfloat128(re), r, r,
                                          SW_FORCE_SIGN0 | SW_EXP_IS_NUM);
  return v_bf16_calc_fp_special_b(cls, cls, SW_RSQRT, result);
}

// sqrt/rsqrt of m (the mantissa with the low exponent bit) from a quadratic,
// then +-(e >> 1) added to the exponent field as an integer.
#define __TPC_MATH_SQRT_RSQRT_F16(input, SHIFT, FID2, FID0, OP, FUNC)          \
  const short128 e = v_f16_extract_exp_b(input);                               \
  const half128 cls = v_f16_fclass_b(input);                                   \
  const half128 m = v_f16_form_fp_num_b(as_half128(e & 1), input, input,       \
                    SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM);             \
  const short128 adj = (e << 9) & (short)0xfc00;                               \
  half128 r;                                                                   \
  __TPC_MATH_POLY2_F16(m, SHIFT, e_func_variant_sqrt_rsqrt, FID2, FID0, r)     \
  const half128 result = as_half128(as_short128(r) OP adj);                    \
  return v_f16_calc_fp_special_b(cls, cls, FUNC, result);

__attribute__((always_inline)) half128 sqrt_f16(half128 input) {
  __TPC_MATH_SQRT_RSQRT_F16(input, 8, e_f16_sqrt_poly_m2_c2c1,
                            e_f16_sqrt_poly_m2_c0, +, SW_SQRT)
}

__attribute__((always_inline)) half128 rsqrt_f16(half128 input) {
  __TPC_MATH_SQRT_RSQRT_F16(input, 7, e_f16_rsqrt_poly_m3_c2c1,
                            e_f16_rsqrt_poly_m3_c0, -, SW_RSQRT)
}

__attribute__((always_inline)) bfloat128 sqrt_quake_bf16(bfloat128 input) {
  return v_bf16_shr_b(input, 1) + (bf16)8128.0f;
}

//////////////////////////////// SIN / COS / TANH (f32) ////////////////////

__attribute__((always_inline)) float64 sin_f32(float64 input) { return v_sin_f32(input); }
__attribute__((always_inline)) float64 sin_fast_f32(float64 input) { return v_sin_fast_f32(input); }
__attribute__((always_inline)) float64 cos_f32(float64 input) { return v_cos_f32(input); }
__attribute__((always_inline)) float64 tanh_f32(float64 input) { return v_tanh_f32(input); }

__attribute__((always_inline)) float64 erf_f32(float64 input) {
  const float64 abs_x = v_f32_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  const float64 t = abs_x + abs_x;
  float64 result;
  __TPC_MATH_POLY2_F32(t, 17, e_func_variant_tanh, 8, result)
  result = v_f32_mul_vb(result, t, 0, result,
                        v_i32_cmp_less_b(v_f32_extract_exp_b(t), 0));
  result = v_f32_sel_geq_f32_b(t, 8.0f, 1.0f, result);
  result = v_f32_form_fp_num_b(result, input, result);
  return v_f32_sel_grt_u32_b(as_uint64(abs_x), 0x7f800000,
                             as_float(0x7fffffff), result);
}

//////////////////////////////// SIN / COS (16-bit) ///////////////////////

// The reduction of v_sin_f32/v_cos_f32 in f16: k = floor(|x| * 4/pi) rounded
// up to even, |x| - k * pi/4 in three parts, the quadrant (k / 2) & 3, and
// the sin or cos polynomial of the f16 sin/cos LUT (intervals + 16 for cos).
// SIN_X_COND is the quadrant (after removing a shift by pi) that takes the
// sin polynomial: 0 for sin, 1 for cos.
#define __TPC_MATH_SIN_COS_F16(input, SIGN_RES, SIN_X_COND, RESULT)            \
  const half128 abs_x = v_f16_form_fp_num_b(input, input, input,               \
                                            SW_FORCE_SIGN0);                   \
  {                                                                            \
    short128 k = v_convert_f16_to_i16_b(abs_x * __TPC_HALF(0x3d18), SW_RD);    \
    k = k + (k & 1);                                                           \
    const half128 fk = v_convert_i16_to_f16_b(k, SW_RHNE);                     \
    short128 quadrant = v_i16_shr_b(k, 1);                                     \
    half128 reduced = v_f16_mac_b(fk, __TPC_HALF(0x3a48), abs_x, SW_NEG);      \
    const short128 by_pi = quadrant & 2;                                       \
    quadrant = quadrant & 3;                                                   \
    reduced = v_f16_mac_b(fk, __TPC_HALF(0x0bed), reduced, SW_NEG);            \
    const half128 fl_by_pi = v_convert_i16_to_f16_b(by_pi, SW_RHNE);           \
    quadrant = quadrant - by_pi;                                               \
    reduced = v_f16_mac_b(fk, __TPC_HALF(0x0001), reduced, SW_NEG);            \
    SIGN_RES = v_f16_mac_b(fl_by_pi, SIGN_RES, SIGN_RES, SW_NEG);              \
    const bool128 sin_x = v_i16_cmp_eq_b(quadrant, SIN_X_COND);                \
    const half128 abs_reduced = v_f16_form_fp_num_b(reduced, reduced, reduced, \
                                                    SW_FORCE_SIGN0);           \
    ushort128_half128_pair_t entry = v_f16_get_lut_entry_and_interval_start_b( \
        abs_reduced, 6, e_func_variant_sin_cos << 13);                         \
    if (SIN_X_COND == 0)                                                       \
      SIGN_RES = v_f16_sel_less_f16_vb(reduced, 0, -SIGN_RES, SIGN_RES, 0,     \
                                       SIGN_RES, sin_x);                       \
    else                                                                       \
      SIGN_RES = v_f16_sel_grt_f16_vb(reduced, 0, -SIGN_RES, SIGN_RES, 0,      \
                                      SIGN_RES, sin_x);                        \
    entry.v1 = v_u16_add_vb(entry.v1, 16, 0, entry.v1, sin_x, 1);              \
    const half128 d = abs_reduced - entry.v2;                                  \
    half128_pair_t c = v_f16_lookup_2c(entry.v1, 442, SW_BV16,                 \
                                       (half128_pair_t){0});                   \
    RESULT = v_f16_lookup_1c(entry.v1, 443, SW_BV16, abs_reduced);             \
    c.v1 = v_f16_mac_b(c.v2, d, c.v1);                                         \
    RESULT = v_f16_mac_b(c.v1, d, RESULT);                                     \
    RESULT = v_f16_mul_vb(abs_reduced, RESULT, 0, RESULT, sin_x);              \
    RESULT = v_f16_sel_less_f16_b(SIGN_RES, 0, -RESULT, RESULT);               \
  }

// NaN for |x| > 3216 and for inf and NaN.
#define __TPC_MATH_SIN_COS_F16_SPECIAL(RESULT)                                 \
  RESULT = v_f16_sel_grt_f16_b(abs_x, __TPC_HALF(0x6a48), __TPC_HALF(0x7fff),  \
                               RESULT);                                        \
  RESULT = v_f16_sel_grt_u16_b(as_ushort128(abs_x), 0x7c00,                    \
                               __TPC_HALF(0x7fff), RESULT);

__attribute__((always_inline)) half128 sin_fast_f16(half128 input) {
  half128 sign_res = v_f16_sel_grt_f16_b(input, 0, 1.0, -1.0);
  half128 result;
  __TPC_MATH_SIN_COS_F16(input, sign_res, 0, result)
  return result;
}

__attribute__((always_inline)) half128 sin_f16(half128 input) {
  half128 sign_res = v_f16_sel_grt_f16_b(input, 0, 1.0, -1.0);
  half128 result;
  __TPC_MATH_SIN_COS_F16(input, sign_res, 0, result)
  __TPC_MATH_SIN_COS_F16_SPECIAL(result)
  return result;
}

__attribute__((always_inline)) half128 cos_fast_f16(half128 input) {
  half128 sign_res = 1.0;
  half128 result;
  __TPC_MATH_SIN_COS_F16(input, sign_res, 1, result)
  return result;
}

__attribute__((always_inline)) half128 cos_f16(half128 input) {
  half128 sign_res = 1.0;
  half128 result;
  __TPC_MATH_SIN_COS_F16(input, sign_res, 1, result)
  __TPC_MATH_SIN_COS_F16_SPECIAL(result)
  return result;
}

// bf16 sin/cos: the reduction in f32 (both halves of the vector, truncating
// |x| * 4/pi), the reduced value rounded to bf16 half away from zero, and the
// bf16 sin/cos LUTs: a line for sin, a quadratic for cos, at intervals
// + 16 * quadrant. NaN for |x| > 8192 and for inf and NaN.
#define __TPC_MATH_SIN_COS_BF16(input, IS_COS, RESULT)                         \
  {                                                                            \
    const ushort128 abs_bits = as_ushort128(input) & 0x7fff;                   \
    short128 sign = IS_COS ? (short128)0                                       \
                           : as_short128(as_ushort128(input) >> 15);           \
    float128 r = v_convert_bf16_to_f32_all_b(as_bfloat128(abs_bits));          \
    int64 k0 = v_convert_f32_to_i32_b(r.v1 * as_float(0x3fa2f983), SW_RZ);     \
    int64 k1 = v_convert_f32_to_i32_b(r.v2 * as_float(0x3fa2f983), SW_RZ);     \
    k0 = (k0 & 1) + k0;                                                        \
    k1 = (k1 & 1) + k1;                                                        \
    short128 quadrant = v_convert_int32_to_i16_single_b(k0, 0, 0, SW_RD, 0);   \
    const float64 f0 = v_convert_i32_to_f32_b(k0, SW_RHNE);                    \
    const float64 f1 = v_convert_i32_to_f32_b(k1, SW_RHNE);                    \
    quadrant = v_convert_int32_to_i16_single_b(k1, 0, 1, SW_RD, quadrant);     \
    r.v1 = v_f32_mac_b(f0, as_float(0xbf490000), r.v1);                        \
    r.v2 = v_f32_mac_b(f1, as_float(0xbf490000), r.v2);                        \
    quadrant = v_i16_shr_b(quadrant, 1);                                       \
    r.v1 = v_f32_mac_b(f0, as_float(0xb97da000), r.v1);                        \
    r.v2 = v_f32_mac_b(f1, as_float(0xb97da000), r.v2);                        \
    const short128 by_pi = quadrant & 2;                                       \
    quadrant = quadrant & 3;                                                   \
    r.v1 = v_f32_mac_b(f0, as_float(0xb3222169), r.v1);                        \
    r.v2 = v_f32_mac_b(f1, as_float(0xb3222169), r.v2);                        \
    quadrant = quadrant - by_pi;                                               \
    sign = sign ^ v_i16_shr_b(by_pi, 1);                                       \
    const bfloat128 reduced = v_convert_f32_to_bf16_all_b(r, SW_RHAZ);         \
    const short128 offset = quadrant << 4;                                     \
    const bool128 cos_x = v_i16_cmp_eq_b(quadrant, IS_COS ? 0 : 1);            \
    const bfloat128 abs_reduced = as_bfloat128(as_ushort128(reduced) & 0x7fff);\
    const bool128 keep_sign = cos_x | (IS_COS ? v_bf16_cmp_less_b(reduced, 0)  \
                                              : v_bf16_cmp_grt_b(reduced, 0)); \
    ushort128_bfloat128_pair_t entry =                                         \
        v_bf16_get_lut_entry_and_interval_start_b(abs_reduced, 3,              \
                                                  e_func_variant_sin_cos << 13);\
    sign = v_i16_xor_vb(sign, 1, 0, sign, keep_sign, 1);                       \
    const bfloat128 d = abs_reduced - entry.v2;                                \
    if (IS_COS) {                                                              \
      entry.v1 = v_u16_or_vb(entry.v1, as_ushort128(offset), 0, entry.v1, cos_x);\
      entry.v1 = v_u16_add_vb(entry.v1, 16, 0, entry.v1, cos_x);               \
      bfloat128_pair_t c = v_bf16_lookup_2c(entry.v1, e_bf16_sin_cos_poly2_m4_c2c1,\
                                            SW_BV16, (bfloat128_pair_t){0});   \
      RESULT = v_bf16_lookup_1c(entry.v1, e_bf16_sin_cos_poly2_m4_c0, SW_BV16, d);\
      c.v1 = v_bf16_mac_b(c.v2, d, c.v1);                                      \
      RESULT = v_bf16_mac_b(c.v1, d, RESULT);                                  \
    } else {                                                                   \
      entry.v1 = entry.v1 | as_ushort128(offset);                              \
      bfloat128_pair_t c = v_bf16_lookup_2c(entry.v1, e_bf16_sin_cos_linear_m4,\
                                            SW_BV16, (bfloat128_pair_t){0});   \
      RESULT = v_bf16_mac_b(c.v2, d, c.v1);                                    \
    }                                                                          \
    RESULT = v_bf16_mul_vb(abs_reduced, RESULT, 0, RESULT, cos_x, 1);          \
    const bool128 negate = v_i16_cmp_eq_b(sign, 1);                            \
    if (IS_COS)                                                                \
      RESULT = v_bf16_sub_vb(0, RESULT, 0, RESULT, negate);                    \
    else                                                                       \
      RESULT = as_bfloat128(v_i16_xor_vb(as_short128(RESULT), (short)0x8000,   \
                                         0, as_short128(RESULT), negate));     \
    RESULT = v_bf16_sel_grt_u16_b(abs_bits, 0x4600, __TPC_BF16(0x7fff), RESULT);\
  }

__attribute__((always_inline)) bfloat128 sin_bf16(bfloat128 input) {
  bfloat128 result;
  __TPC_MATH_SIN_COS_BF16(input, 0, result)
  return result;
}

__attribute__((always_inline)) bfloat128 cos_bf16(bfloat128 input) {
  bfloat128 result;
  __TPC_MATH_SIN_COS_BF16(input, 1, result)
  return result;
}

//////////////////////////////// TANH / SIGMOID / GELU (16-bit) ///////////

__attribute__((always_inline)) half128 tanh_f16(half128 input) {
  const half128 abs_x = v_f16_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  const bool128 below_1 = v_i16_cmp_less_b(v_f16_extract_exp_b(input), 0);
  half128 result;
  __TPC_MATH_POLY2_F16(abs_x, 6, e_func_variant_tanh, e_bf16_tanh,
                       e_bf16_tanh_c0, result)
  result = v_f16_mul_vb(result, abs_x, 0, result, below_1);
  result = v_f16_sel_geq_f16_b(abs_x, 8.0, 1.0, result);
  result = v_f16_form_fp_num_b(result, input, result);
  return v_f16_sel_grt_u16_b(as_ushort128(abs_x), 0x7c00, __TPC_HALF(0x7fff),
                             result);
}

__attribute__((always_inline)) half128 sigmoid_f16(half128 input) {
  return v_f16_mac_b(tanh_f16(input * (half)0.5), 0.5, 0.5);
}

__attribute__((always_inline)) bfloat128 tanh_bf16(bfloat128 input) {
  const bfloat128 abs_x = v_bf16_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  const short128 e = v_bf16_extract_exp_b(input);
  const bfloat128 cls = v_bf16_fclass_b(input);
  bfloat128 result;
  __TPC_MATH_POLY2_BF16(abs_x, 4, e_func_variant_tanh,
                        e_bf16_tanh_poly2_m3_c2c1, e_bf16_tanh_poly2_m3_c0, result)
  result = v_bf16_mul_vb(result, abs_x, 0, result, v_i16_cmp_less_b(e, 0));
  result = v_bf16_sel_grt_i16_b(e, 1, 1.0, result);
  result = v_bf16_form_fp_num_b(result, input, result);
  return v_bf16_calc_fp_special_b(cls, cls, SW_TANH, result);
}

__attribute__((always_inline)) short128 tanh_i16(short128 input, short tanhIntervalShift, short tanhIntervalStartMask, char tanhMSAC0diffABToC, char tanhMSAC1diffABToC) {
  const short128 abs_x = v_i16_abs_b(input);
  const ushort128 interval = as_ushort128(v_i16_shr_b(abs_x, tanhIntervalShift));
  const short128 offset = abs_x & tanhIntervalStartMask;
  short128_pair_t c = v_i16_lookup_2c(interval, e_i16_tanh, SW_BV16,
                                      (short128_pair_t){0});
  short128 result = v_i16_lookup_1c(interval, e_i16_tanh_c0, SW_BV16, offset);
  c.v1 = v_i16_msac_b(c.v2, offset, tanhMSAC0diffABToC, 0,
                      SW_RHU | SW_NORMALIZE_AB, c.v1);
  result = v_i16_msac_b(c.v1, offset, tanhMSAC1diffABToC, 0,
                        SW_RHU | SW_NORMALIZE_AB, result);
  return v_i16_sub_vb(0, result, 0, result, v_i16_cmp_less_b(input, 0));
}

__attribute__((always_inline)) half128 gelu_f16(half128 x) {
  const bool128 low = v_f16_cmp_less_b(x, __TPC_HALF(0xc408));
  const bool128 outside = v_f16_cmp_grt_b(x, __TPC_HALF(0x43a0)) | low;
  half128 result = v_f16_add_vb(0, 0, 0, x, low);
  const half128 s = v_f16_add_vb(x, 132.0, 0, 0, outside, 1);
  const half128 g = v_f16_sub_vb(s, 132.0, 0, 0, outside, 1);
  const ushort128 entry = v_u16_sub_vb(as_ushort128(s), 0x80, 0, 0, outside, 1);
  const half128 d = v_f16_sub_vb(x, g, 0, 0, outside, 1);
  half128_pair_t c = v_f16_lookup_2c(entry, 285, SW_BV16, (half128_pair_t){0});
  half128 p = v_f16_lookup_1c(entry, 286, SW_BV16, d);
  c.v1 = v_f16_mac_vb(d, c.v2, c.v1, 0, outside, 1);
  p = v_f16_mac_vb(d, c.v1, p, 0, outside, 1);
  return v_f16_add_vb(p, 0, 0, result, outside, 1);
}

//////////////////////////////// SINH / COSH (f16) ////////////////////////

__attribute__((always_inline)) half128 cosh_cephes_f16(half128 input) {
  const half128 abs_x = v_f16_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  const half128 e = exp_cephes_f16(abs_x);
  half128 result = (e + reciprocal_f16(e)) * (half)0.5;
  return v_f16_sel_grt_f16_b(abs_x, __TPC_HALF(0x498b), __TPC_HALF(0x7c00),
                             result);
}

__attribute__((always_inline)) half128 sinh_cephes_f16(half128 input) {
  const half128 abs_x = v_f16_form_fp_num_b(input, input, input, SW_FORCE_SIGN0);
  const half128 x2 = input * input;
  half128 q = v_f16_mac_b(__TPC_HALF(0x0aad), x2, __TPC_HALF(0x2044));
  q = v_f16_mac_b(q, x2, __TPC_HALF(0x3155));
  const half128 small = v_f16_mac_b(q * x2, input, input);
  const half128 e_pos = exp_cephes_f16(abs_x);
  const half128 e_neg = exp_cephes_f16(abs_x * (half)-1.0);
  const bool128 above_1 = v_f16_cmp_grt_b(abs_x, 1.0);
  half128 big = e_pos * (half)0.5 - e_neg * (half)0.5;
  big = v_f16_mul_vb(big, -1.0, 0, big,
                     above_1 & v_f16_cmp_less_b(input, 0));
  half128 result = v_f16_sel_grt_f16_b(abs_x, 1.0, big, small);
  return v_f16_sel_grt_f16_vb(input, 0, __TPC_HALF(0x7c00), __TPC_HALF(0xfc00),
                              0, result,
                              v_f16_cmp_grt_b(abs_x, __TPC_HALF(0x498b)));
}

//////////////////////////////// MOD / DIV /////////////////////////////////

__attribute__((always_inline)) float64 mod_f32(float64 input_x, float64 input_y) {
  const float64 abs_y = v_f32_form_fp_num_b(input_y, input_y, input_y, SW_FORCE_SIGN0);
  const float64 abs_x = v_f32_form_fp_num_b(input_x, input_x, input_x, SW_FORCE_SIGN0);
  const float64 cls_x = v_f32_fclass_b(abs_x);
  float64 q = abs_x * reciprocal_f32(abs_y);
  q = v_f32_calc_fp_special_b(cls_x, v_f32_fclass_b(abs_y), SW_DIV, q);
  q = v_f32_nearbyint_b(q, SW_RHNE);
  float64 result = abs_x - abs_y * q;
  result = v_f32_add_vb(result, abs_y, 0, result, v_f32_cmp_less_b(result, 0.0f));
  result = v_f32_form_fp_num_b(result, input_x, result);
  const float64 nan = as_float(0x7fffffff);
  const uint64 bx = as_uint64(abs_x), by = as_uint64(abs_y);
  result = v_f32_sel_grt_u32_b(bx, 0x7f800000, nan, result);
  result = v_f32_sel_grt_u32_b(by, 0x7f800000, nan, result);
  result = v_f32_sel_eq_u32_b(bx, 0x7f800000, nan, result);
  result = v_f32_sel_eq_u32_b(by, 0, nan, result);
  return v_f32_sel_eq_u32_vb(by, 0x7f800000, input_x, result, 0, result,
                             v_u32_cmp_neq_b(bx, 0x7f800000));
}

__attribute__((always_inline)) bfloat128 div_bf16(bfloat128 x, bfloat128 y) {
  const float128 fy = v_convert_bf16_to_f32_all_b(y);
  const float128 fx = v_convert_bf16_to_f32_all_b(x);
  const float128 q = v_f32_mul_x2_b(fx, v_reciprocal_f32(fy.v1),
                                    v_reciprocal_f32(fy.v2));
  return v_convert_f32_to_bf16_all_b(q, SW_RHNE);
}

__attribute__((always_inline)) bfloat128 mod_bf16(bfloat128 input_x, bfloat128 input_y) {
  const bfloat128 abs_y = v_bf16_form_fp_num_b(input_y, input_y, input_y, SW_FORCE_SIGN0);
  const bfloat128 abs_x = v_bf16_form_fp_num_b(input_x, input_x, input_x, SW_FORCE_SIGN0);
  const float128 fy = v_convert_bf16_to_f32_all_b(abs_y);
  const float128 fx = v_convert_bf16_to_f32_all_b(abs_x);
  const float128 fq = v_f32_mul_x2_b(fx, v_reciprocal_f32(fy.v1),
                                     v_reciprocal_f32(fy.v2));
  bfloat128 q = v_convert_f32_to_bf16_all_b(fq, SW_RHNE);
  q = v_bf16_nearbyint_b(q, SW_RD);
  bfloat128 result = abs_x - abs_y * q;
  result = v_bf16_add_vb(result, abs_y, 0, result, v_bf16_cmp_less_b(result, 0));
  result = v_bf16_form_fp_num_b(result, input_x, result);
  const bfloat128 nan = __TPC_BF16(0x7fff);
  const ushort128 bx = as_ushort128(abs_x), by = as_ushort128(abs_y);
  result = v_bf16_sel_grt_u16_b(bx, 0x7f80, nan, result);
  result = v_bf16_sel_grt_u16_b(by, 0x7f80, nan, result);
  result = v_bf16_sel_eq_u16_b(bx, 0x7f80, nan, result);
  result = v_bf16_sel_eq_u16_b(by, 0, nan, result);
  return v_bf16_sel_eq_u16_vb(by, 0x7f80, input_x, result, 0, result,
                              v_u16_cmp_neq_b(bx, 0x7f80));
}

//////////////////////////////// CEIL //////////////////////////////////////

__attribute__((always_inline)) float64 ceil_f32(float64 input) {
  return v_f32_nearbyint_b(input, SW_RU);
}

__attribute__((always_inline)) bfloat128 ceil_bf16(bfloat128 input) {
  return v_bf16_nearbyint_b(input, SW_RU);
}

__attribute__((always_inline)) half128 ceil_f16(half128 input) {
  return v_f16_nearbyint_b(input, SW_RU);
}

#undef __TPC_BF16
#undef __TPC_HALF
#undef __TPC_MATH_POLY2
#undef __TPC_MATH_POLY2_F32
#undef __TPC_MATH_POLY2_F16
#undef __TPC_MATH_POLY2_BF16
#undef __TPC_MATH_CUSTOM_FAST_RECIP
#undef __TPC_MATH_RECIP_CEPHES
#undef __TPC_MATH_SQRT_RSQRT_F32
#undef __TPC_MATH_SQRT_RSQRT_F16
#undef __TPC_MATH_SIN_COS_F16
#undef __TPC_MATH_SIN_COS_F16_SPECIAL
#undef __TPC_MATH_SIN_COS_BF16

