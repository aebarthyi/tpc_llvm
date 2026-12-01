//===-- tpc-math-exp.c - The code of tpc-math-exp.h ---------------*- C -*-===//
//
// The functions that tpc-math-exp.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

////////////////////////////////////////////////////////////////////////////////
/// Helpers
////////////////////////////////////////////////////////////////////////////////

#define __TPC_MX_F32(bits) (*(const float64 *)&(bits))
#define __TPC_MX_I32(v) (*(const int64 *)&(v))
#define __TPC_MX_U32(v) (*(const uint64 *)&(v))
#define __TPC_MX_BF16(bits) (*(const bfloat128 *)&(bits))
#define __TPC_MX_F16(bits) (*(const half128 *)&(bits))
#define __TPC_MX_I16(v) (*(const short128 *)&(v))
#define __TPC_MX_U16(v) (*(const ushort128 *)&(v))

////////////////////////////////////////////////////////////////////////////////
/// e^x and 2^x, f32
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) float64 exp_f32(float64 input) { return v_exp_f32(input); }

__attribute__((always_inline)) float64 fast_exp_dn_clamp_f32(float64 input) {
    const float64 t = v_f32_mul_b(input, 0x1.715476p+0f, 0, 0, 1, 0);
    const float64 n = v_f32_nearbyint_b(t, SW_RD, 0, 1, 0);
    float64 f = v_f32_sub_b(t, n, 0, 0, 1, 0);
    f = v_f32_add_b(f, 1.0f, 0, 0, 1, 0);
    const int64 e = v_convert_f32_to_i32_b(n, SW_RD, 0, 1, 0);
    const float64 r = v_f32_form_fp_num_b(__TPC_MX_F32(e), 0.0f, f,
                                          SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM, 0, 1, 0);
    return v_f32_sel_leq_f32_b(t, -126.0f, 0.0f, r, 0, 0, 1, 0);
}

__attribute__((always_inline)) float64 exp_cephes_fast_f32(float64 input) {
    float64 z = v_f32_mac_b(input, 0x1.715476p+0f, 0.5f, 0, 1, 0);
    z = v_f32_nearbyint_b(z, SW_RD, 0, 1, 0);
    float64 r = v_f32_mac_b(z, 0x1.63p-1f, input, SW_NEG, 1, 0);
    r = v_f32_mac_b(z, -0x1.bd0106p-13f, r, SW_NEG, 1, 0);
    float64 p = v_f32_mac_b(r, 0x1.1299c8p-7f, 0x1.576612p-5f, 0, 1, 0);
    p = v_f32_mac_b(p, r, 0x1.5553a6p-3f, 0, 1, 0);
    p = v_f32_mac_b(p, r, 0x1.fffd02p-2f, 0, 1, 0);
    p = v_f32_mac_b(p, r, 1.0f, 0, 1, 0);
    p = v_f32_mac_b(p, r, 1.0f, 0, 1, 0);
    int64 n = v_convert_f32_to_i32_b(z, SW_RD, 0, 1, 0);
    n = v_i32_shl_b(n, 23, 0, 0, 1, 0);
    const int64 bits = __TPC_MX_I32(p) + n;
    return __TPC_MX_F32(bits);
}

__attribute__((always_inline)) float64 exp_cephes_f32(float64 input) {
    float64 result = exp_cephes_fast_f32(input);
    result = v_f32_sel_leq_f32_b(input, -0x1.5d581p+6f, 0.0f, result, 0, 0, 1, 0);
    const int64 inf = 0x7f800000;
    result = v_f32_sel_geq_f32_b(input, 0x1.62e354p+6f, __TPC_MX_F32(inf), result, 0, 0, 1, 0);
    const uint64 abs_bits = __TPC_MX_U32(input) & 0x7fffffffU;
    return v_f32_sel_grt_u32_b(abs_bits, 0x7f800000U, input, result, 0, 0, 1, 0);
}

// 2^f for |f| <= 1/2: a degree-7 polynomial.
static inline float64 __tpc_mx_pow2_poly_f32(float64 f)
{
    float64 p = v_f32_mac_b(f, 0x1.e9b152p-17f, 0x1.43b7eep-13f, 0, 1, 0);
    p = v_f32_mac_b(p, f, 0x1.5d9336p-10f, 0, 1, 0);
    p = v_f32_mac_b(p, f, 0x1.3b2a8p-7f, 0, 1, 0);
    p = v_f32_mac_b(p, f, 0x1.c6b088p-5f, 0, 1, 0);
    p = v_f32_mac_b(p, f, 0x1.ebfbep-3f, 0, 1, 0);
    p = v_f32_mac_b(p, f, 0x1.62e43p-1f, 0, 1, 0);
    return v_f32_mac_b(p, f, 1.0f, 0, 1, 0);
}

__attribute__((always_inline)) float64 pow2_fast_f32(float64 input) {
    const float64 n = v_f32_nearbyint_b(input, SW_RHNE, 0, 1, 0);
    const float64 f = v_f32_sub_b(input, n, 0, 0, 1, 0);
    int64 e = v_convert_f32_to_i32_b(n, SW_RD, 0, 1, 0);
    e = v_i32_shl_b(e, 23, 0, 0, 1, 0);
    const float64 p = __tpc_mx_pow2_poly_f32(f);
    const int64 bits = e + __TPC_MX_I32(p);
    return __TPC_MX_F32(bits);
}

////////////////////////////////////////////////////////////////////////////////
/// x^y, f32
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) float64 pow_f32(float64 base, float64 exp) {
    const float64 x = base, y = exp;
    const int64 inf_bits = 0x7f800000, nan_bits = 0x7fffffff;
    const float64 inf = __TPC_MX_F32(inf_bits), nan = __TPC_MX_F32(nan_bits);
    const float log2_e = 0x1.715476p+0f;

    // x = m 2^k.
    const int64 biased = v_f32_extract_exp_b(x, SW_BIASED, 0, 1, 0);
    const uint64 mant = v_u32_and_b(__TPC_MX_U32(x), 0x7fffffU, 0, 0, 1, 0);
    const int64 e_m = v_i32_sel_grt_u32_b(mant, 0x3504f3U, 126, 127, 0, 0, 1, 0);
    const float64 m = v_f32_form_fp_num_ie_b(*(const char256 *)&e_m, 0.0f, x, SW_EXP_IS_NUM, 0, 1, 0);
    const float64 t = v_f32_add_b(m, -1.0f, 0, 0, 1, 0);
    float64 q = v_f32_mac_b(t, -0x1.40c02p-4f, 0x1.0aa1dep-3f, 0, 1, 0);
    q = v_f32_mac_b(q, t, -0x1.0e964ep-3f, 0, 1, 0);
    q = v_f32_mac_b(q, t, 0x1.2202f6p-3f, 0, 1, 0);
    q = v_f32_mac_b(q, t, -0x1.542e08p-3f, 0, 1, 0);
    q = v_f32_mac_b(q, t, 0x1.99aa6ap-3f, 0, 1, 0);
    q = v_f32_mac_b(q, t, -0x1.00041ep-2f, 0, 1, 0);
    q = v_f32_mac_b(q, t, 0x1.55554p-2f, 0, 1, 0);
    q = v_f32_mac_b(q, t, -0x1.fffff8p-2f, 0, 1, 0);
    q = v_f32_mac_b(q, t, 0x1.6e4c12p-31f, 0, 1, 0);
    const float64 k = v_convert_i32_to_f32_b(biased - e_m, SW_RHNE, 0, 1, 0);
    // 1 + q as s_hi + s_lo.
    const float64 s_hi = q + 1.0f;
    const float64 s_lo = q + (1.0f - s_hi);

    // b = y t log2 e and its error b_lo.
    const float64 yt = y * t;
    const float64 yt_err = v_f32_mac_b(y, t, yt, SW_NEG, 1, 0);
    const float64 a = yt * log2_e;
    float64 a_err = v_f32_mac_b(log2_e, yt, a, SW_NEG, 1, 0);
    a_err = v_f32_mac_b(0x1.4ae0cp-26f, yt, a_err, SW_NEG, 1, 0);
    a_err = v_f32_mac_b(log2_e, yt_err, a_err, 0, 1, 0);
    const float64 b = a - a_err;
    const float64 b_lo = (a - b) - a_err;
    // d = b (s_hi + s_lo) and its error d_lo.
    const float64 c = s_hi * b;
    float64 c_err = v_f32_mac_b(b, s_hi, c, SW_NEG, 1, 0);
    c_err = v_f32_mac_b(b_lo, s_hi, c_err, SW_NEG, 1, 0);
    c_err = v_f32_mac_b(b, s_lo, c_err, SW_NEG, 1, 0);
    const float64 d = c - c_err;
    const float64 d_lo = (c - d) - c_err;
    // g = y k + d and its error g_lo.
    const float64 yk = y * k;
    const float64 yk_err = v_f32_mac_b(k, y, yk, SW_NEG, 1, 0);
    const float64 f = yk + d;
    const float64 f_lo = d + (yk - f);
    const float64 lo = (d_lo + f_lo) - yk_err;
    const float64 g = f + lo;
    const float64 g_lo = lo + (f - g);

    // 2^g (1 + g_lo ln 2).
    const float64 n = v_f32_nearbyint_b(g, SW_RHNE, 0, 1, 0);
    const float64 frac = g - n;
    int64 ni = v_convert_f32_to_i32_b(n, SW_RD, 0, 1, 0);
    ni = v_i32_sel_less_i32_b(ni, -126, -126, ni, 0, 0, 1, 0);
    const float64 p = __tpc_mx_pow2_poly_f32(frac);
    const int64 bits = v_i32_shl_b(ni, 23, 0, 0, 1, 0) + __TPC_MX_I32(p);
    const float64 two_g = __TPC_MX_F32(bits);
    float64 r = v_f32_mac_b(g_lo * 0x1.62e43p-1f, two_g, two_g, 0, 1, 0);

    // Special cases.
    r = v_f32_sel_eq_f32_b(x, 1.0f, 1.0f, r, 0, 0, 1, 0);
    const bool64 neg_x = v_f32_cmp_less_b(x, 0.0f, 0, (bool64){0}, 1, 0);
    const float64 floor_y = v_f32_nearbyint_b(y, SW_RD, 0, 1, 0);
    const bool64 int_y = v_f32_cmp_eq_b(floor_y, y, 0, (bool64){0}, 1, 0);
    const int64 iy = v_convert_f32_to_i32_b(y, SW_RD, 0, 1, 0);
    const bool64 odd_y = v_i32_cmp_eq_b(v_i32_and_b(iy, 1, 0, 0, 1, 0), 1, 0, (bool64){0}, 1, 0);
    r = v_f32_sub_vb(0.0f, r, 0, r, int_y & neg_x & odd_y, 0);
    r = v_f32_sel_geq_f32_b(g, 129.0f, inf, r, 0, 0, 1, 0);
    r = v_f32_sel_grt_u32_b(__TPC_MX_U32(r) & 0x7fffffffU, 0x7f800000U, inf, r, 0, 0, 1, 0);
    const bool64 frac_y = v_f32_cmp_neq_b(floor_y, y, 0, (bool64){0}, 1, 0);
    r = v_f32_mov_vb(nan, 0, r, frac_y & neg_x, 0);
    r = v_f32_sel_eq_f32_b(y, 1.0f, x, r, 0, 0, 1, 0);
    const float64 abs_x = v_f32_abs_b(x, 0, 0, 1, 0);
    const bool64 y_neg_inf = v_f32_cmp_leq_b(y, -0x1.fffffep+127f, 0, (bool64){0}, 1, 0);
    r = v_f32_sel_grt_f32_vb(abs_x, 1.0f, 0.0f, r, 0, r, y_neg_inf, 0);
    r = v_f32_sel_less_f32_vb(abs_x, 1.0f, inf, r, 0, r, y_neg_inf, 0);
    const bool64 y_pos_inf = v_f32_cmp_geq_b(y, 0x1.fffffep+127f, 0, (bool64){0}, 1, 0);
    r = v_f32_sel_grt_f32_vb(abs_x, 1.0f, inf, r, 0, r, y_pos_inf, 0);
    r = v_f32_sel_less_f32_vb(abs_x, 1.0f, 0.0f, r, 0, r, y_pos_inf, 0);
    const bool64 x_neg_inf = v_f32_cmp_less_b(x, -0x1.fffffep+127f, 0, (bool64){0}, 1, 0);
    r = v_f32_sel_grt_f32_vb(y, 0.0f, inf, r, 0, r, x_neg_inf, 0);
    r = v_f32_sel_less_f32_vb(y, 0.0f, 0.0f, r, 0, r, x_neg_inf, 0);
    const bool64 x_pos_inf = v_f32_cmp_geq_b(x, 0x1.fffffep+127f, 0, (bool64){0}, 1, 0);
    r = v_f32_sel_grt_f32_vb(y, 1.0f, inf, r, 0, r, x_pos_inf, 0);
    const float64 class_x = v_f32_fclass_b(x, 0, 0, 1, 0);
    const float64 class_y = v_f32_fclass_b(y, 0, 0, 1, 0);
    return v_f32_calc_fp_special_b(class_x, class_y, SW_POW, r, 1, 0);
}

////////////////////////////////////////////////////////////////////////////////
/// log, f32
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) float64 log_f32(float64 input) {
    const float64 result = v_log_fast_f32(input);
    const float64 fclass = v_f32_fclass_b(input, 0, 0, 1, 0);
    return v_f32_calc_fp_special_b(fclass, fclass, SW_LOG, result, 1, 0);
}

////////////////////////////////////////////////////////////////////////////////
/// e^x and 2^x, bf16
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) bfloat128 fast_exp_dn_clamp_bf16(bfloat128 input) {
    const bfloat128 t = v_bf16_mul_b(input, (bfloat)0x1.72p+0f, 0, 0, 1, 0);
    const bfloat128 n = v_bf16_nearbyint_b(t, SW_RD, 0, 1, 0);
    bfloat128 f = v_bf16_sub_b(t, n, 0, 0, 1, 0);
    f = v_bf16_add_b(f, (bfloat)1.0f, 0, 0, 1, 0);
    const short128 e = v_convert_bf16_to_i16_b(n, SW_RD, 0, 1, 0);
    const bfloat128 r = v_bf16_form_fp_num_b(__TPC_MX_BF16(e), (bfloat)0.0f, f,
                                             SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM, 0, 1, 0);
    return v_bf16_sel_leq_bf16_b(t, (bfloat)-126.0f, (bfloat)0.0f, r, 0, 0, 1, 0);
}

__attribute__((always_inline)) bfloat128 exp_bf16(bfloat128 input) {
    const short128 neg_inf = (short)0xff80, pos_inf = 0x7f80;
    bfloat128 z = v_bf16_mac_b(input, (bfloat)0x1.72p+0f, (bfloat)0.5f, 0, 1, 0);
    z = v_bf16_nearbyint_b(z, SW_RD, 0, 1, 0);
    const short128 n = v_convert_bf16_to_i16_b(z, SW_RD, 0, 1, 0);
    bfloat128 r = v_bf16_mac_b(z, (bfloat)-0x1.6p-1f, input, 0, 1, 0);
    r = v_bf16_mac_b(z, (bfloat)-0x1.72p-8f, r, 0, 1, 0);
    bfloat128 x = v_bf16_sel_leq_bf16_b(input, (bfloat)-0x1.5ep+6f, __TPC_MX_BF16(neg_inf), input, 0, 0, 1, 0);
    x = v_bf16_sel_grt_bf16_b(x, (bfloat)0x1.62p+6f, __TPC_MX_BF16(pos_inf), x, 0, 0, 1, 0);
    const bfloat128 r15 = v_bf16_add_b(r, (bfloat)1.5f, 0, 0, 1, 0);
    const ushort128 idx = v_u16_sub_b(__TPC_MX_U16(r15), 0x3f47, SW_SAT, 0, 1, 0);
    const bfloat128 m = v_bf16_lookup_1c(idx, 138, SW_BV16, 0, 1, 0);
    const short128 bits = v_i16_shl_b(n, 7, 0, 0, 1, 0) + __TPC_MX_I16(m);
    const bfloat128 fclass = v_bf16_fclass_b(x, 0, 0, 1, 0);
    return v_bf16_calc_fp_special_b(fclass, fclass, SW_EXP, __TPC_MX_BF16(bits), 1, 0);
}

// e^x without a table, from t = x log2 e: n = floor(t), 2^(t - n) by a
// degree-4 polynomial, n put in the exponent field; 0 when t <= -87.5 (x
// below about -60.5).
static inline bfloat128 __tpc_mx_exp_nolut_bf16(bfloat128 t)
{
    const short128 n = v_convert_bf16_to_i16_b(t, SW_RD, 0, 1, 0);
    const bfloat128 f = v_bf16_sub_b(t, v_convert_i16_to_bf16_b(n, SW_RHNE, 0, 1, 0), 0, 0, 1, 0);
    bfloat128 p = v_bf16_mac_b((bfloat)0x1.3cp-7f, f, (bfloat)0x1.c6p-5f, 0, 1, 0);
    p = v_bf16_mac_b(p, f, (bfloat)0x1.ecp-3f, 0, 1, 0);
    p = v_bf16_mac_b(p, f, (bfloat)0x1.62p-1f, 0, 1, 0);
    p = v_bf16_mac_b(p, f, (bfloat)1.0f, 0, 1, 0);
    const bfloat128 r = v_bf16_form_fp_num_ie_b(*(const char256 *)&n, (bfloat)0.0f, p,
                                                SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM, 0, 1, 0);
    return v_bf16_sel_leq_bf16_b(t, (bfloat)-0x1.5ep+6f, (bfloat)0.0f, r, 0, 0, 1, 0);
}

__attribute__((always_inline)) bfloat128 exp_fast_nolut(bfloat128 input) {
    const bfloat128 fclass = v_bf16_fclass_b(input, 0, 0, 1, 0);
    const bfloat128 t = v_bf16_mul_b(input, (bfloat)0x1.72p+0f, 0, 0, 1, 0);
    const bfloat128 r = __tpc_mx_exp_nolut_bf16(t);
    return v_bf16_calc_fp_special_b(fclass, fclass, SW_EXP, r, 1, 0);
}

__attribute__((always_inline)) bfloat128 exp_approximated_4th_order_bf16(bfloat128 input) {
    const short128 pos_inf = 0x7f80;
    const bfloat128 fclass = v_bf16_fclass_b(input, 0, 0, 1, 0);
    const bfloat128 t = v_bf16_mul_b(input, (bfloat)0x1.72p+0f, 0, 0, 1, 0);
    bfloat128 r = __tpc_mx_exp_nolut_bf16(t);
    r = v_bf16_sel_grt_bf16_b(t, (bfloat)0x1.62p+6f, __TPC_MX_BF16(pos_inf), r, 0, 0, 1, 0);
    return v_bf16_calc_fp_special_b(fclass, fclass, SW_EXP, r, 1, 0);
}

__attribute__((always_inline)) bfloat128 fast_pow2_bf16(bfloat128 input) {
    const bfloat128 n = v_bf16_nearbyint_b(input, SW_RD, 0, 1, 0);
    bfloat128 f = v_bf16_sub_b(input, n, 0, 0, 1, 0);
    f = v_bf16_add_b(f, (bfloat)1.0f, 0, 0, 1, 0);
    const short128 e = v_convert_bf16_to_i16_b(n, SW_RD, 0, 1, 0);
    bfloat128 r = v_bf16_form_fp_num_b(__TPC_MX_BF16(e), (bfloat)0.0f, f,
                                       SW_ADD_BIAS | SW_FORCE_SIGN0 | SW_EXP_IS_NUM, 0, 1, 0);
    r = v_bf16_sel_leq_bf16_b(input, (bfloat)-126.0f, (bfloat)0x1p-126f, r, 0, 0, 1, 0);
    return v_bf16_sel_geq_bf16_b(input, (bfloat)117.0f, (bfloat)0x1p+117f, r, 0, 0, 1, 0);
}

__attribute__((always_inline)) bfloat128 pow2_bf16(bfloat128 input) {
    const short128 bits = __TPC_MX_I16(input);
    const ushort128 sign = v_u16_shr_b(__TPC_MX_U16(input), 15, 0, 0, 1, 0);
    const short128 abs_bits = bits & 0x7fff;
    const short128 e = v_bf16_extract_exp_b(__TPC_MX_BF16(abs_bits), 0, 0, 1, 0);
    const bool128 e_pos = v_i16_cmp_geq_b(e, 0, 0, (bool128){0}, 1, 0);
    // The fraction bits of |x|.
    ushort128 m = __TPC_MX_U16(bits) & 0x7f;
    m = v_u16_shl_vb(m, e, 0, m, e_pos, 0);
    const short128 sh = v_i16_min_b(-e, 8, 0, 0, 1, 0);
    m = v_u16_or_vb(m, 0x80, 0, m, e_pos, 1);
    m = v_u16_shr_vb(m, sh, 0, m, e_pos, 1);
    const ushort128 frac = m & 0x7f;
    // floor(x).
    short128 fl = v_convert_bf16_to_i16_b(input, SW_RZ, 0, 1, 0);
    const bool128 exact = v_u16_cmp_eq_b(frac, 0, 0, (bool128){0}, 1, 0);
    fl = v_i16_add_vb(fl, __TPC_MX_I16(sign), 0, fl, exact, 0);
    fl = fl - __TPC_MX_I16(sign);
    // 2^(x - floor(x)) from 1 +- frac: 1 + f for x >= 0, 2 - f for x < 0.
    bfloat128 u = v_bf16_form_fp_num_b((bfloat)1.0f, __TPC_MX_BF16(sign), __TPC_MX_BF16(frac),
                                       SW_SIGN_LSB, 0, 1, 0);
    const bool128 neg = v_u16_cmp_eq_b(sign, 1, 0, (bool128){0}, 1, 0);
    u = v_bf16_add_vb(u, (bfloat)3.0f, 0, u, neg, 0);
    const ushort128_bfloat128_pair_t lut =
        v_bf16_get_lut_entry_and_interval_start_b(u, 5, 0, (ushort128_bfloat128_pair_t){0}, 1, 0);
    const bfloat128 off = v_bf16_sub_b(u, lut.v2, 0, 0, 1, 0);
    const bfloat128 c0 = v_bf16_lookup_1c(lut.v1, e_bf16_pow2_c0, SW_BV16, 0, 1, 0);
    const bfloat256 c1c2 = v_bf16_lookup_2c(lut.v1, e_bf16_pow2, SW_BV16, (bfloat256){0}, 1, 0);
    bfloat128 p = v_bf16_mac_b(c1c2.v2, off, c1c2.v1, 0, 1, 0);
    p = v_bf16_mac_b(p, off, c0, 0, 1, 0);
    const short128 pe = v_bf16_extract_exp_b(p, SW_BIASED, 0, 1, 0);
    const short128 re = pe + fl;
    const bfloat128 r = v_bf16_form_fp_num_b(__TPC_MX_BF16(re), __TPC_MX_BF16(sign), p,
                                             SW_EXP_IS_NUM | SW_FORCE_SIGN0, 0, 1, 0);
    const short128 inf = 0x7f80;
    short128 rb = v_i16_sel_less_i16_b(re, 255, __TPC_MX_I16(r), inf, 0, 0, 1, 0);
    rb = v_i16_sel_grt_i16_b(re, 0, rb, 0x7fff, 0, 0, 1, 0);
    bfloat128 res = v_bf16_sel_less_bf16_b(input, (bfloat)128.0f, __TPC_MX_BF16(rb), __TPC_MX_BF16(inf), 0, 0, 1, 0);
    const short128 two_class = 64;  // fclass of 2.0: positive normal
    const bfloat128 fclass = v_bf16_fclass_b(input, 0, 0, 1, 0);
    res = v_bf16_calc_fp_special_b(__TPC_MX_BF16(two_class), fclass, SW_POW, res, 1, 0);
    const short128 out = v_i16_sel_less_u16_b(__TPC_MX_U16(input), 0xc2fc, __TPC_MX_I16(res), 0, 0, 0, 1, 0);
    return __TPC_MX_BF16(out);
}

////////////////////////////////////////////////////////////////////////////////
/// log, bf16
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) bfloat128 log2_bf16(bfloat128 input) {
    const short128 e = v_bf16_extract_exp_b(input, 0, 0, 1, 0);
    const ushort128 cleared = v_u16_and_b(__TPC_MX_U16(input), 0xfffc, 0, 0, 1, 0);
    const ushort128_bfloat128_pair_t lut = v_bf16_get_lut_entry_and_interval_start_b(
        __TPC_MX_BF16(cleared), 0, SW_LUT_LOG, (ushort128_bfloat128_pair_t){0}, 1, 0);
    const ushort128 kind = v_u16_and_b(lut.v1, 3, 0, 0, 1, 0);
    const bfloat128 start1 = v_bf16_form_fp_num_b((bfloat)1.0f, lut.v2, lut.v2, 0, 0, 1, 0);
    const bfloat128 start = v_bf16_sel_eq_u16_b(kind, 2, lut.v2, start1, 0, 0, 1, 0);
    const bfloat128 xs = v_bf16_form_fp_num_b(start, input, input, 0, 0, 1, 0);
    const bfloat128 off = v_bf16_sub_b(xs, start, 0, 0, 1, 0);
    const bfloat256 c0c1 = v_bf16_lookup_2c(lut.v1, e_bf16_log2_linear_interleaved_m5, SW_BV16,
                                           (bfloat256){0}, 1, 0);
    bfloat128 r = v_bf16_mac_b(c0c1.v2, off, c0c1.v1, 0, 1, 0);
    const bfloat128 fe = v_convert_i16_to_bf16_b(e, SW_RHNE, 0, 1, 0);
    const bool128 outer = v_u16_cmp_eq_b(kind, 0, 0, (bool128){0}, 1, 0);
    const bfloat128 xm1 = v_bf16_add_b(xs, (bfloat)-1.0f, 0, 0, 1, 0);
    r = v_bf16_mul_vb(r, xm1, 0, r, outer, 1);
    r = v_bf16_add_vb(r, fe, 0, r, outer, 0);
    const bfloat128 fclass = v_bf16_fclass_b(input, 0, 0, 1, 0);
    return v_bf16_calc_fp_special_b(fclass, fclass, SW_LOG, r, 1, 0);
}

__attribute__((always_inline)) bfloat128 log_bf16(bfloat128 input) {
    return v_bf16_mul_b(log2_bf16(input), (bfloat)0x1.62p-1f, 0, 0, 1, 0);
}

__attribute__((always_inline)) bfloat128 log2_cephes_bf16(bfloat128 x) {
    short128 e = v_bf16_extract_exp_b(x, 0, 0, 1, 0);
    const char256 exp_126 = 126;
    const bfloat128 m = v_bf16_form_fp_num_ie_b(exp_126, x, x, SW_EXP_IS_NUM, 0, 1, 0);
    const bool128 low = v_bf16_cmp_less_b(m, (bfloat)0x1.6ap-1f, 0, (bool128){0}, 1, 0);
    const bfloat128 scale = v_bf16_sel_less_bf16_b(m, (bfloat)0x1.6ap-1f, (bfloat)2.0f, (bfloat)1.0f, 0, 0, 1, 0);
    const bfloat128 t = v_bf16_mac_b(m, scale, (bfloat)-1.0f, 0, 1, 0);
    e = v_i16_add_vb(e, 1, 0, e, low, 1);
    bfloat128 p = v_bf16_mac_b(t, (bfloat)0x1.2p-4f, (bfloat)-0x1.d8p-4f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)0x1.dep-4f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)-0x1.fcp-4f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)0x1.24p-3f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)-0x1.56p-3f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)0x1.9ap-3f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)-0x1p-2f, 0, 1, 0);
    p = v_bf16_mac_b(t, p, (bfloat)0x1.56p-2f, 0, 1, 0);
    const bfloat128 t2 = t * t;
    const bfloat128 t3p = t * (t2 * p);
    const bfloat128 y = v_bf16_mac_b(t2, (bfloat)-0.5f, t3p, 0, 1, 0);
    const bfloat128 y_l = y * (bfloat)0x1.c6p-2f;
    const bfloat128 t_l = v_bf16_mac_b(t, (bfloat)0x1.c6p-2f, y_l, 0, 1, 0);
    const bfloat128 r = v_convert_i16_to_bf16_b(e, SW_RHNE, 0, 1, 0) + (t + (y + t_l));
    const bfloat128 fclass = v_bf16_fclass_b(x, 0, 0, 1, 0);
    return v_bf16_calc_fp_special_b(fclass, fclass, SW_LOG, r, 1, 0);
}

__attribute__((always_inline)) bfloat128 log1p_bf16(bfloat128 input) {
    const bfloat128 u = v_bf16_add_b(input, (bfloat)1.0f, 0, 0, 1, 0);
    const short128 ub = __TPC_MX_I16(u);
    const short128 be = v_bf16_extract_exp_b(u, SW_BIASED, 0, 1, 0);
    const ushort128 mant = v_u16_and_b(__TPC_MX_U16(u), 0x7f, 0, 0, 1, 0);
    const short128 bias = v_i16_sel_grt_u16_b(mant, 53, 127, 128, 0, 0, 1, 0);
    const short128 k = be - bias;
    const bfloat128 two_k = v_bf16_form_fp_num_b(__TPC_MX_BF16(k), (bfloat)0.0f, (bfloat)0.0f,
                                                 SW_EXP_IS_NUM | SW_ADD_BIAS, 0, 1, 0);
    bfloat128 c = v_bf16_mac_b((bfloat)1.5f, two_k, (bfloat)-1.0f, 0, 1, 0);
    c = v_bf16_sel_less_u16_b(__TPC_MX_U16(be), __TPC_MX_U16(bias), (bfloat)0.0f, c, 0, 0, 1, 0);
    const short128 ne = 126 - k;
    const bfloat128 two_nk = v_bf16_form_fp_num_b(__TPC_MX_BF16(ne), (bfloat)0.0f, (bfloat)0.0f,
                                                  SW_EXP_IS_NUM, 0, 1, 0);
    bfloat128 f = v_bf16_mac_b(input - c, two_nk, (bfloat)-0.25f, 0, 1, 0);
    f = v_bf16_sel_less_u16_b(__TPC_MX_U16(be), __TPC_MX_U16(bias), input, f, 0, 0, 1, 0);
    bfloat128 p = v_bf16_mac_b(f, (bfloat)0x1.46p-2f, (bfloat)-0x1.0cp-1f, 0, 1, 0);
    p = v_bf16_mac_b(f, p, (bfloat)0x1.42p-11f, 0, 1, 0);
    p = v_bf16_mac_b(f, p, f, 0, 1, 0);
    const bfloat128 k1 = v_convert_i16_to_bf16_b(k + 1, SW_RHNE, 0, 1, 0);
    p = v_bf16_mac_b((bfloat)0.5f, k1, p, 0, 1, 0);
    p = v_bf16_mac_b((bfloat)0x1.8cp-3f, k1, p, 0, 1, 0);
    const short128 r = v_i16_sel_grt_i16_b(ub, 0x7f80, ub, __TPC_MX_I16(p), 0, 0, 1, 0);
    return __TPC_MX_BF16(r);
}

////////////////////////////////////////////////////////////////////////////////
/// x^y, bf16
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) bfloat128 pow_bf16(bfloat128 x, bfloat128 y) {
    const short128 inf = 0x7f80;
    const short128 xb = __TPC_MX_I16(x), yb = __TPC_MX_I16(y);
    const short128 axb = v_i16_and_b(xb, 0x7fff, 0, 0, 1, 0);
    const bfloat128 p = pow2_bf16(y * log2_cephes_bf16(__TPC_MX_BF16(axb)));
    // y an integer (by truncation), or not finite.
    const short128 yi = v_convert_bf16_to_i16_b(y, SW_RZ, 0, 1, 0);
    const bool128 int_y = v_bf16_cmp_eq_b(y, v_convert_i16_to_bf16_b(yi, SW_RHNE, 0, 1, 0), 0,
                                          (bool128){0}, 1, 0);
    const bool128 int_or_nonfinite = v_i16_cmp_grt_vb(yb & 0x7fff, 0x7f7f, 0, int_y, int_y, 1);
    const bfloat128 class_x = v_bf16_fclass_b(x, 0, 0, 1, 0);
    const bfloat128 class_y = v_bf16_fclass_b(y, 0, 0, 1, 0);
    const short128 cx = __TPC_MX_I16(class_x), cy = __TPC_MX_I16(class_y);
    // p with the sign of x for odd y.
    const short128 sign = v_i16_sel_eq_i16_b(yi, 1, 0, xb, SW_MASK_EQ_ZERO, 0, 1, 0);
    const bfloat128 sp = v_bf16_form_fp_num_b(p, __TPC_MX_BF16(sign), p, 0, 0, 1, 0);
    // Infinite y, then infinite x.
    const short128 zero_if_pos = v_i16_sel_geq_i16_b(yb, 0, 0, inf, 0, 0, 1, 0);
    const short128 inf_if_pos = v_i16_sel_geq_i16_b(yb, 0, inf, 0, 0, 0, 1, 0);
    const short128 inf_y = v_i16_sel_less_i16_b(axb, 0x3f80, zero_if_pos, inf_if_pos, 0, 0, 1, 0);
    short128 r = v_i16_sel_eq_i16_b(cy, 0x81, __TPC_MX_I16(sp), inf_y, SW_MASK_EQ_ZERO, 0, 1, 0);
    r = v_i16_sel_eq_i16_b(cx, 0x81, r, inf_if_pos, SW_MASK_EQ_ZERO, 0, 1, 0);
    bfloat128 neg_inf_x = __TPC_MX_BF16(inf_if_pos);
    neg_inf_x = v_bf16_form_fp_num_vb(neg_inf_x, __TPC_MX_BF16(yi), neg_inf_x, SW_SIGN_LSB, neg_inf_x,
                                      int_or_nonfinite, 0);
    r = v_i16_sel_neq_i16_b(xb, (short)0xff80, r, __TPC_MX_I16(neg_inf_x), 0, 0, 1, 0);
    // x = -1.
    short128 m1 = v_i16_sel_eq_i16_b(yi, 1, 0x3f80, (short)0xbf80, SW_MASK_EQ_ZERO, 0, 1, 0);
    m1 = v_i16_sel_eq_i16_b(yi, 0x7fff, 0x3f80, m1, 0, 0, 1, 0);
    const bfloat128 rm = v_bf16_sel_eq_bf16_b(x, (bfloat)-1.0f, __TPC_MX_BF16(m1), __TPC_MX_BF16(r), 0, 0, 1, 0);
    // Negative x with non-integer y, and x = -0.
    short128 s = __TPC_MX_I16(rm);
    s = v_i16_sel_eq_i16_vb(cx, 6, s, 0x7fff, SW_MASK_EQ_ZERO, s, int_or_nonfinite, 1);
    const bool128 y_neg_normal = v_i16_cmp_eq_b(cy, 2, 0, (bool128){0}, 1, 0);
    s = v_i16_sel_eq_i16_vb(cx, 8, s, (short)0xff80, SW_MASK_EQ_ZERO, s, y_neg_normal, 0);
    const bool128 y_pos_normal = v_i16_cmp_eq_b(cy, 64, 0, (bool128){0}, 1, 0);
    s = v_i16_sel_eq_i16_vb(cx, 8, s, 0, SW_MASK_EQ_ZERO, s, y_pos_normal, 0);
    const bfloat128 res = v_bf16_calc_fp_special_b(class_x, class_y, SW_POW, __TPC_MX_BF16(s), 1, 0);
    return v_bf16_sel_eq_bf16_b(x, (bfloat)1.0f, (bfloat)1.0f, res, 0, 0, 1, 0);
}

////////////////////////////////////////////////////////////////////////////////
/// e^x and 2^x, f16
////////////////////////////////////////////////////////////////////////////////

// 2^(u - 1) for u in [1, 2]: a degree-2 polynomial from the f16 pow2 tables
// (444/445), the interval from the top 2 mantissa bits.
static inline half128 __tpc_mx_pow2_lut_f16(half128 u)
{
    const ushort128_half128_pair_t lut =
        v_f16_get_lut_entry_and_interval_start_b(u, 8, 0, (ushort128_half128_pair_t){0}, 1, 0);
    const half128 off = v_f16_sub_b(u, lut.v2, 0, 0, 1, 0);
    const half128 c0 = v_f16_lookup_1c(lut.v1, e_f16_pow2_poly_m2_c0, SW_BV16, 0, 1, 0);
    const half256 c1c2 = v_f16_lookup_2c(lut.v1, e_f16_pow2_poly_m2_c2c1, SW_BV16, (half256){0}, 1, 0);
    const half128 p = v_f16_mac_b(c1c2.v2, off, c1c2.v1, 0, 1, 0);
    return v_f16_mac_b(p, off, c0, 0, 1, 0);
}

__attribute__((always_inline)) half128 exp_cephes_f16(half128 input) {
    const short128 inf = 0x7c00, nan = 0x7fff;
    half128 z = v_f16_mac_b(input, (half)0x1.714p+0f, (half)0.5f, 0, 1, 0);
    z = v_f16_nearbyint_b(z, SW_RD, 0, 1, 0);
    half128 r = v_f16_mac_b(z, (half)0x1.63p-1f, input, SW_NEG, 1, 0);
    r = v_f16_mac_b(z, (half)-0x1.bdp-13f, r, SW_NEG, 1, 0);
    const half128 r2 = v_f16_mul_b(r, r, 0, 0, 1, 0);
    half128 p = v_f16_mac_b(r, (half)0x1.a0cp-13f, (half)0x1.6e8p-10f, 0, 1, 0);
    p = v_f16_mac_b(p, r, (half)0x1.11p-7f, 0, 1, 0);
    p = v_f16_mac_b(p, r, (half)0x1.554p-5f, 0, 1, 0);
    p = v_f16_mac_b(p, r, (half)0x1.554p-3f, 0, 1, 0);
    p = v_f16_mac_b(p, r, (half)0.5f, 0, 1, 0);
    const half128 r1 = v_f16_add_b(r, (half)1.0f, 0, 0, 1, 0);
    p = v_f16_mac_b(p, r2, r1, 0, 1, 0);
    short128 n = v_convert_f16_to_i16_b(z, SW_RD, 0, 1, 0);
    n = v_i16_shl_b(n, 10, 0, 0, 1, 0);
    const short128 bits = n + __TPC_MX_I16(p);
    half128 res = v_f16_sel_less_f16_b(input, (half)-0x1.368p+3f, (half)0.0f, __TPC_MX_F16(bits), 0, 0, 1, 0);
    res = v_f16_sel_grt_f16_b(input, (half)0x1.62cp+3f, __TPC_MX_F16(inf), res, 0, 0, 1, 0);
    const half128 abs_x = v_f16_abs_b(input, 0, 0, 1, 0);
    return v_f16_sel_grt_u16_b(__TPC_MX_U16(abs_x), 0x7c00, __TPC_MX_F16(nan), res, 0, 0, 1, 0);
}

__attribute__((always_inline)) half128 exp_dn_clamp_f16(half128 input) {
    const short128 inf = 0x7c00;
    const half128 t = v_f16_mul_b(input, (half)0x1.718p+0f, 0, 0, 1, 0);
    const half128 n = v_f16_nearbyint_b(t, SW_RD, 0, 1, 0);
    half128 r = v_f16_mac_b(n, (half)-0x1.6p-1f, input, 0, 1, 0);
    r = v_f16_mac_b(n, (half)-0x1.72p-8f, r, 0, 1, 0);
    const half128 u = v_f16_mac_b(r, (half)0x1.718p+0f, (half)1.0f, 0, 1, 0);
    half128 uc = v_f16_min_b(u, (half)0x1.ffcp+0f, 0, 0, 1, 0);
    uc = v_f16_max_b(uc, (half)1.0f, 0, 0, 1, 0);
    const half128 excess = v_f16_sub_b(u, uc, 0, 0, 1, 0);
    const half128 m = __tpc_mx_pow2_lut_f16(uc);
    short128 e = v_convert_f16_to_i16_b(n, SW_RD, 0, 1, 0);
    e = v_i16_shl_b(e, 10, 0, 0, 1, 0);
    const short128 bits = e + __TPC_MX_I16(m);
    half128 res = v_f16_mac_b(__TPC_MX_F16(bits), excess, __TPC_MX_F16(bits), 0, 1, 0);
    res = v_f16_sel_geq_f16_b(input, (half)0x1.63p+3f, __TPC_MX_F16(inf), res, 0, 0, 1, 0);
    return v_f16_sel_leq_f16_b(input, (half)-0x1.36cp+3f, (half)0.0f, res, 0, 0, 1, 0);
}

__attribute__((always_inline)) half128 exp_f16(half128 input) {
    const short128 inf = 0x7c00;
    const half128 t = v_f16_mac_b((half)0x1.718p+0f, input, (half)0.5f, 0, 1, 0);
    short128 n = v_convert_f16_to_i16_b(t, SW_RZ, 0, 1, 0);
    const bool128 t_neg = v_f16_cmp_less_b(t, (half)0.0f, 0, (bool128){0}, 1, 0);
    n = v_i16_sub_vb(n, 1, 0, n, t_neg, 0);
    const half128 fn = v_convert_i16_to_f16_b(n, SW_RD, 0, 1, 0);
    half128 r = v_f16_mac_b(fn, (half)-0x1.6p-1f, input, 0, 1, 0);
    r = v_f16_mac_b(fn, (half)-0x1.72p-8f, r, 0, 1, 0);
    const half128 y = v_f16_mul_b(r, (half)0x1.718p+0f, 0, 0, 1, 0);
    const bool128 y_pos = v_f16_cmp_geq_b(y, (half)0.0f, 0, (bool128){0}, 1, 0);
    // u = 1 + y for y >= 0: y's fraction, shifted right by its exponent, as
    // the fraction of 1.
    short128 e = 0;
    e = v_f16_extract_exp_vb(y, 0, e, y_pos, 0);
    short128 sh = 0;
    sh = v_i16_min_vb(-e, 11, 0, sh, y_pos, 0);
    const char256 one = 1;
    half128 u = 0;
    u = v_f16_form_fp_num_ie_vb(one, (half)0.0f, y, SW_EXP_IS_NUM | SW_FORCE_SIGN0, u, y_pos, 0);
    u = v_f16_shr_vb(u, sh, 0, u, y_pos, 0);
    half128 u1 = 0;
    u1 = v_f16_or_vb(u, (half)1.0f, 0, u1, y_pos, 0);
    // u = y + 2 for y < 0, and a borrow from n unless its fraction is 0.
    u1 = v_f16_add_vb(y, (half)2.0f, 0, u1, y_pos, 1);
    short128 mant = 0;
    mant = v_i16_and_vb(__TPC_MX_I16(u1), 0x3ff, 0, mant, y_pos, 1);
    bool128 nz = {0};
    nz = v_i16_cmp_neq_vb(mant, 0, 0, nz, y_pos, 1);
    const bool128 y_neg = v_f16_cmp_less_b(y, (half)0.0f, 0, (bool128){0}, 1, 0);
    short128 borrow = 0;
    borrow = v_i16_mov_vb(1, 0, borrow, y_neg & nz, 0);
    const half128 p = __tpc_mx_pow2_lut_f16(u1);
    const short128 pe = v_f16_extract_exp_b(p, SW_BIASED, 0, 1, 0);
    const short128 re = (n - borrow) + pe;
    half128 res = v_f16_form_fp_num_ie_b(*(const char256 *)&re, (half)0.0f, p, SW_EXP_IS_NUM, 0, 1, 0);
    const half128 fclass = v_f16_fclass_b(input, 0, 0, 1, 0);
    res = v_f16_calc_fp_special_b(fclass, fclass, SW_EXP, res, 1, 0);
    res = v_f16_sel_geq_f16_b(input, (half)0x1.63p+3f, __TPC_MX_F16(inf), res, 0, 0, 1, 0);
    return v_f16_sel_leq_f16_b(input, (half)-0x1.36cp+3f, (half)0.0f, res, 0, 0, 1, 0);
}

__attribute__((always_inline)) half128 pow2_f16(half128 input) {
    const short128 inf = 0x7c00, nan = 0x7fff;
    const ushort128 bits = __TPC_MX_U16(input);
    const ushort128 sign = bits >> 15;
    const short128 e = v_f16_extract_exp_b(input, 0, 0, 1, 0);
    ushort128 m = bits & 0x3ff;
    const bool128 e_pos = v_i16_cmp_geq_b(e, 0, 0, (bool128){0}, 1, 0);
    m = v_u16_shl_vb(m, e, 0, m, e_pos, 0);
    const short128 sh = v_i16_min_b(-e, 11, 0, 0, 1, 0);
    m = v_u16_or_vb(m, 0x400, 0, m, e_pos, 1);
    m = v_u16_shr_vb(m, sh, 0, m, e_pos, 1);
    const ushort128 frac = m & 0x3ff;
    short128 fl = v_convert_f16_to_i16_b(input, SW_RZ, 0, 1, 0);
    const bool128 exact = v_u16_cmp_eq_b(frac, 0, 0, (bool128){0}, 1, 0);
    fl = v_i16_add_vb(fl, __TPC_MX_I16(sign), 0, fl, exact, 0);
    half128 u = v_f16_form_fp_num_b((half)1.0f, input, __TPC_MX_F16(frac), 0, 0, 1, 0);
    const bool128 neg = v_u16_cmp_eq_b(sign, 1, 0, (bool128){0}, 1, 0);
    u = v_f16_add_vb((half)3.0f, u, 0, u, neg, 0);
    const half128 p = __tpc_mx_pow2_lut_f16(u);
    const short128 re = v_f16_extract_exp_b(p, SW_BIASED, 0, 1, 0) + (fl - __TPC_MX_I16(sign));
    half128 r = v_f16_form_fp_num_ie_b(*(const char256 *)&re, input, p, SW_EXP_IS_NUM | SW_FORCE_SIGN0, 0, 1, 0);
    r = v_f16_sel_geq_i16_b(re, 31, __TPC_MX_F16(inf), r, 0, 0, 1, 0);
    r = v_f16_sel_leq_i16_b(re, 0, __TPC_MX_F16(nan), r, 0, 0, 1, 0);
    r = v_f16_sel_geq_f16_b(input, (half)0x1.ffcp+3f, __TPC_MX_F16(inf), r, 0, 0, 1, 0);
    r = v_f16_sel_leq_f16_b(input, (half)-14.0f, (half)0.0f, r, 0, 0, 1, 0);
    const half128 two_class = v_f16_fclass_b((half)2.0f, 0, 0, 1, 0);
    const half128 fclass = v_f16_fclass_b(input, 0, 0, 1, 0);
    return v_f16_calc_fp_special_b(two_class, fclass, SW_POW, r, 1, 0);
}

////////////////////////////////////////////////////////////////////////////////
/// log, f16
////////////////////////////////////////////////////////////////////////////////

__attribute__((always_inline)) half128 log2_cephes_f16(half128 input) {
    short128 e = v_f16_extract_exp_b(input, 0, 0, 1, 0);
    const half128 m = v_f16_form_fp_num_b((half)0.5f, input, input, 0, 0, 1, 0);
    const half128 scale = v_f16_sel_less_f16_b(m, (half)0x1.6ap-1f, (half)2.0f, (half)1.0f, 0, 0, 1, 0);
    const half128 t = v_f16_mac_b(m, scale, (half)-1.0f, 0, 1, 0);
    const bool128 high = v_f16_cmp_geq_b(m, (half)0x1.6ap-1f, 0, (bool128){0}, 1, 0);
    e = v_i16_add_vb(e, 1, 0, e, high, 0);
    half128 p = v_f16_mac_b(t, (half)0x1.204p-4f, (half)-0x1.d7cp-4f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)0x1.de4p-4f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)-0x1.fccp-4f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)0x1.23cp-3f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)-0x1.554p-3f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)0x1.998p-3f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)-0x1p-2f, 0, 1, 0);
    p = v_f16_mac_b(t, p, (half)0x1.554p-2f, 0, 1, 0);
    const half128 t2 = t * t;
    const half128 t3p = t * (t2 * p);
    const half128 y = v_f16_mac_b(t2, (half)-0.5f, t3p, 0, 1, 0);
    const half128 y_l = v_f16_mul_b(y, (half)0x1.c54p-2f, 0, 0, 1, 0);
    const half128 t_l = v_f16_mac_b(t, (half)0x1.c54p-2f, y_l, 0, 1, 0);
    half128 r = v_f16_add_b(t_l, y, 0, 0, 1, 0);
    r = v_f16_add_b(r, t, 0, 0, 1, 0);
    r = v_f16_add_b(r, v_convert_i16_to_f16_b(e, SW_RHNE, 0, 1, 0), 0, 0, 1, 0);
    const half128 fclass = v_f16_fclass_b(input, 0, 0, 1, 0);
    return v_f16_calc_fp_special_b(fclass, fclass, SW_LOG, r, 1, 0);
}

__attribute__((always_inline)) half128 log_f16(half128 input) {
    return v_f16_mul_b(log2_cephes_f16(input), (half)0x1.63p-1f, 0, 0, 1, 0);
}

////////////////////////////////////////////////////////////////////////////////
/// x^y, f16
////////////////////////////////////////////////////////////////////////////////

// The end of pow_f16 and pow_accurate_f16, given p = |x|^y (x^y for
// non-integer y) and odd = y is an odd integer. In this order: -p for x < 0
// and odd y; y = 0 gives 1; y = 1 gives x; y <= -65504 gives 0 or +inf by |x|
// against 1, y >= 65504 +inf or 0; x <= -65504 gives +inf or 0 by the sign of
// y; x >= 65504 with |y| > 1 the same; calc_fp_special (POW) last.
static inline half128 __tpc_mx_pow_end_f16(half128 x, half128 y, half128 p, bool128 odd)
{
    const short128 inf_bits = 0x7c00;
    const half128 inf = __TPC_MX_F16(inf_bits);
    const half128 max = 0x1.ffcp+15f;
    half128 r = v_f16_sel_less_f16_vb(x, (half)0.0f, -p, p, 0, p, odd, 0);
    r = v_f16_sel_eq_f16_b(y, (half)0.0f, (half)1.0f, r, 0, 0, 1, 0);
    r = v_f16_sel_eq_f16_b(y, (half)1.0f, x, r, 0, 0, 1, 0);
    const half128 abs_x = v_f16_abs_b(x, 0, 0, 1, 0);
    const half128 abs_y = v_f16_abs_b(y, 0, 0, 1, 0);
    const bool128 y_neg_inf = v_f16_cmp_leq_b(y, -max, 0, (bool128){0}, 1, 0);
    r = v_f16_sel_grt_f16_vb(abs_x, (half)1.0f, (half)0.0f, r, 0, r, y_neg_inf, 0);
    r = v_f16_sel_less_f16_vb(abs_x, (half)1.0f, inf, r, 0, r, y_neg_inf, 0);
    const bool128 y_pos_inf = v_f16_cmp_geq_b(y, max, 0, (bool128){0}, 1, 0);
    r = v_f16_sel_grt_f16_vb(abs_x, (half)1.0f, inf, r, 0, r, y_pos_inf, 0);
    r = v_f16_sel_less_f16_vb(abs_x, (half)1.0f, (half)0.0f, r, 0, r, y_pos_inf, 0);
    const bool128 x_neg_inf = v_f16_cmp_less_b(x, -max, 0, (bool128){0}, 1, 0);
    r = v_f16_sel_grt_f16_vb(y, (half)0.0f, inf, r, 0, r, x_neg_inf, 0);
    r = v_f16_sel_less_f16_vb(y, (half)0.0f, (half)0.0f, r, 0, r, x_neg_inf, 0);
    const bool128 x_pos_inf = v_f16_cmp_geq_b(x, max, 0, (bool128){0}, 1, 0);
    const bool128 big = v_f16_cmp_grt_vb(abs_y, (half)1.0f, 0, x_pos_inf, x_pos_inf, 0);
    r = v_f16_sel_grt_f16_vb(y, (half)0.0f, inf, r, 0, r, big, 0);
    r = v_f16_sel_less_f16_vb(y, (half)0.0f, (half)0.0f, r, 0, r, big, 0);
    const half128 class_x = v_f16_fclass_b(x, 0, 0, 1, 0);
    const half128 class_y = v_f16_fclass_b(y, 0, 0, 1, 0);
    return v_f16_calc_fp_special_b(class_x, class_y, SW_POW, r, 1, 0);
}

__attribute__((always_inline)) half128 pow_f16(half128 base, half128 exp) {
    const short128 yi = v_convert_f16_to_i16_b(exp, SW_RD, 0, 1, 0);
    const bool128 int_y = v_f16_cmp_eq_b(exp, v_convert_i16_to_f16_b(yi, SW_RHNE, 0, 1, 0), 0,
                                         (bool128){0}, 1, 0);
    const half128 a = v_f16_abs_vb(base, 0, base, int_y, 0);
    const half128 p = pow2_f16(v_f16_mul_b(exp, log2_cephes_f16(a), 0, 0, 1, 0));
    bool128 odd = {0};
    odd = v_i16_cmp_eq_vb(yi & 1, 1, 0, odd, int_y, 0);
    return __tpc_mx_pow_end_f16(base, exp, p, odd);
}

__attribute__((always_inline)) half128 pow_accurate_f16(half128 base, half128 exp) {
    const half128 fy = v_f16_nearbyint_b(exp, SW_RD, 0, 1, 0);
    const bool128 int_y = v_f16_cmp_eq_b(exp, fy, 0, (bool128){0}, 1, 0);
    const half128 a = v_f16_abs_vb(base, 0, base, int_y, 0);
    const float128 a32 = v_convert_f16_to_f32_all_b(a, 0, (float128){0}, 1, 0);
    const float128 y32 = v_convert_f16_to_f32_all_b(exp, 0, (float128){0}, 1, 0);
    float128 p32;
    p32.v1 = v_pow2_f32(y32.v1 * v_log2_f32(a32.v1));
    p32.v2 = v_pow2_f32(y32.v2 * v_log2_f32(a32.v2));
    const half128 p = v_convert_f32_to_f16_all_b(p32, SW_RHNE, 0, 1, 0);
    const short128 yi = v_convert_f16_to_i16_b(exp, SW_RD, 0, 1, 0);
    bool128 odd = {0};
    odd = v_i16_cmp_eq_vb(yi & 1, 1, 0, odd, int_y, 0);
    return __tpc_mx_pow_end_f16(base, exp, p, odd);
}

////////////////////////////////////////////////////////////////////////////////
/// e^x, fp8 (f8_143)
////////////////////////////////////////////////////////////////////////////////

// An f8 lookup of every byte: LOOKUP_1C BV8_0 then BV8_1 on the same bytes.
static inline minifloat256 __tpc_mx_f8_lookup(minifloat256 x, const int fid)
{
    const ushort128 bytes = *(const ushort128 *)&x;
    ushort128 r = v_u16_lookup_1c(bytes, fid, SW_BV8_0, 0, 1, 0);
    r = v_u16_lookup_1c(bytes, fid, SW_BV8_1, r, 1, 0);
    return *(const minifloat256 *)&r;
}

__attribute__((always_inline)) minifloat256 fast_exp_hf8(minifloat256 val) { return __tpc_mx_f8_lookup(val, 290); }

__attribute__((always_inline)) minifloat256 fast_exp_no_implicit_scale_hf8(minifloat256 val) {
    return __tpc_mx_f8_lookup(val, 294);
}

#undef __TPC_MX_F32
#undef __TPC_MX_I32
#undef __TPC_MX_U32
#undef __TPC_MX_BF16
#undef __TPC_MX_F16
#undef __TPC_MX_I16
#undef __TPC_MX_U16

