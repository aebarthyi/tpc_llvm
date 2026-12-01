//===-- tpc-math-exp.h - Exponential, logarithm and power ---------*- C -*-===//
//
// Exponential, logarithm and power functions: e^x, 2^x, log, log2, log1p and
// x^y for f32, bf16, f16 and fp8 (f8_143) vectors, as Habana's compiler
// supplies them. Each computes what Habana's compiler computes, bit for bit on
// the simulator, by the same operations in the same order; the comments say
// what the results are for the inputs that need care (zeros, infinities, NaN,
// denormals and the overflow and underflow ranges).
//
// Several functions read the special-function lookup tables by function id.
// Included by tpc-special.h.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-math-exp.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_MATH_EXP_H_INCLUDED)
#define TPC_MATH_EXP_H_INCLUDED

// e^x: the same code as v_exp_f32 (2^n times a table polynomial; 0 for
// x <= -87.336, +inf for x >= 88.722, NaN unchanged). As Habana's, it gives
// twice e^x for x = k ln 2 (rounded to f32) with k odd, and 2 for x in
// [2.07e-8, 2.98e-8]: n = x log2 e + 1/2 rounded to nearest even can leave a
// reduced argument r of exactly -1, and the zero mantissa of r + 2 then skips
// the -1 on the exponent.
float64 exp_f32(float64 input);

// e^x ~ 2^n (1 + f), n = floor(x log2 e), f = x log2 e - n: no table and no
// polynomial. Gives 0 when x log2 e <= -126 (no denormals); nothing else is
// special-cased.
float64 fast_exp_dn_clamp_f32(float64 input);

// e^x the cephes way without a table: n = floor(x log2 e + 1/2), r = x - n ln 2
// (ln 2 in two parts), e^r by a degree-5 polynomial, n added to the exponent
// field. Not defined where 2^n overflows or underflows, or for inf and NaN.
float64 exp_cephes_fast_f32(float64 input);

// exp_cephes_fast_f32, with 0 for x <= -87.336, +inf for x >= 88.722 and NaN
// unchanged.
float64 exp_cephes_f32(float64 input);

// 2^x: n = x rounded to nearest, 2^(x - n) by the polynomial, n added to the
// exponent field. Not defined where 2^n overflows or underflows, or for inf
// and NaN.
float64 pow2_fast_f32(float64 input);

// x^y = 2^(y log2 x) with y log2 x in double-float: x = m 2^k, m in
// [sqrt(1/2), sqrt(2)), ln m = t (1 + q(t)) for t = m - 1 and a degree-9 q,
// then y t log2 e, times (1 + q), plus y k, each with its rounding error.
// 2^g by pow2_fast_f32's polynomial (exponent clamped at -126) times
// 1 + g_lo ln 2. Then, in this order: x = 1 gives 1; x < 0 with odd integer
// y negates; g >= 129 or a NaN result gives +inf; x < 0 with non-integer y
// gives NaN (0x7fffffff); y = 1 gives x; y = -inf or +inf (|y| >= FLT_MAX)
// gives 0 or +inf by |x| against 1; x = -inf gives +inf or 0 by the sign of
// y; x >= FLT_MAX with y > 1 gives +inf; calc_fp_special (POW) last. So, as
// in Habana's code, an overflow with x < 0 and odd y gives +inf, and x = -0
// with an integer y keeps the value of the polynomial path, which
// calc_fp_special leaves alone: 2^-126 for y >= 2, 1.7e38 for y = -1.
float64 pow_f32(float64 base, float64 exp);

// ln x: v_log_fast_f32 (the cephes reduction and degree-9 polynomial), with
// the special values from calc_fp_special: -inf for +-0, NaN for x < 0 and
// NaN, +inf for +inf. Unlike v_log_f32, which selects them by comparisons,
// a denormal x counts as zero (-inf).
float64 log_f32(float64 input);

// The bf16 fast_exp_dn_clamp_f32: 2^n (1 + f) for x log2 e (log2 e rounded
// to bf16), 0 when that is <= -126.
bfloat128 fast_exp_dn_clamp_bf16(bfloat128 input);

// e^x: n = floor(x log2 e + 1/2), r = x - n ln 2 (ln 2 in two bf16 parts),
// 2^n times e^r from lookup table 138 indexed by the bits of r + 1.5 minus
// 0x3f47 (saturating at 0). x <= -87.5 counts as -inf and x > 88.5 as +inf;
// calc_fp_special (EXP) then gives 0, +inf, 1 for +-0 and NaN for NaN.
bfloat128 exp_bf16(bfloat128 input);

// e^x without a table (see above); calc_fp_special (EXP) gives 1 for +-0, 0
// for -inf, +inf for +inf and NaN for NaN. Large finite x is not clamped.
bfloat128 exp_fast_nolut(bfloat128 input);

// exp_fast_nolut, and +inf when x log2 e > 88.5 (x above about 61.2).
bfloat128 exp_approximated_4th_order_bf16(bfloat128 input);

// 2^x ~ 2^n (1 + f), n = floor(x), f = x - n. x <= -126 gives 2^-126 and
// x >= 117 gives 2^117; NaN and the infinities are not special-cased.
bfloat128 fast_pow2_bf16(bfloat128 input);

// 2^x: floor(x) from the fraction bits of |x|, 2^f for the fraction by a
// degree-2 polynomial from lookup tables 389/396 (interval from the top 5
// mantissa bits), its exponent plus floor(x). A biased exponent >= 255 gives
// +inf, <= 0 gives 0x7fff, x >= 128 gives +inf; calc_fp_special (POW, base 2)
// handles +-0, the infinities and NaN, and x <= -126 (or a negative NaN)
// gives 0.
bfloat128 pow2_bf16(bfloat128 input);

// log2 x from the LOG intervals of get_lut_entry (on x with the 2 low bits
// cleared) and a linear polynomial from lookup table 136: for intervals with
// low bits 0 the polynomial plus the exponent of x, otherwise (x near 1) the
// polynomial times (x' - 1) where x' is x moved into the interval's binade.
// calc_fp_special (LOG) gives -inf for +-0 and denormals, NaN for x < 0 and
// NaN, +inf for +inf.
bfloat128 log2_bf16(bfloat128 input);

// ln x = log2_bf16(x) times ln 2 (in bf16).
bfloat128 log_bf16(bfloat128 input);

// log2 x the cephes way in bf16: x = m 2^e with m in [1/2, 1), t = m - 1 or
// 2m - 1 (m < 0.707), log1p(t) = t - t^2/2 + t^3 P(t) with a degree-8 P,
// times log2 e as 1 + 0.443, plus e. calc_fp_special (LOG) for the special
// values.
bfloat128 log2_cephes_bf16(bfloat128 x);

// log(1 + x): u = 1 + x = 2^(k+1) (1 + f) with 1 + f in [0.707, 1.414), f
// computed from x as (x - (1.5 2^k - 1)) 2^-(k+1) - 1/4; log1p(f) by a
// degree-3 polynomial, plus (k + 1) ln 2 in two parts. For u < 1.414 the
// polynomial takes x itself, but k + 1 is still added, so x in (-1, -0.293)
// gives a wrong result (-0.5 gives -1.37), as in Habana's code. A positive NaN
// u gives u; no other special value is handled (-1 gives -90).
bfloat128 log1p_bf16(bfloat128 input);

// x^y = pow2_bf16(y log2_cephes_bf16(|x|)), then by the fclass of x and y
// (bits: 0 -inf, 1 -normal, 2 -denormal, 3 -0, 4 +0, 5 +denormal, 6 +normal,
// 7 +inf, 8-9 NaN), in this order: the sign of x for odd integer y
// (truncated y); y = +-inf gives 0 or +inf by |x| against 1 and the sign of
// y; x = +-inf gives +inf for y >= 0 (sign bit clear) and 0 otherwise, for
// x = -inf negated when y is an odd integer or not finite (its truncation
// saturates odd); x = -1 gives +-1 by the parity of y (1 for |y| >= 32767);
// x < 0 (normal or denormal) with finite non-integer y gives 0x7fff; x = -0
// gives -inf for negative normal y and +0 for positive normal y;
// calc_fp_special (POW); x = 1 gives 1.
bfloat128 pow_bf16(bfloat128 x, bfloat128 y);

// e^x the cephes way in f16: n = floor(x log2 e + 1/2), r = x - n ln 2 (ln 2
// in two parts), e^r = 1 + r + r^2 P(r) with a degree-5 P, n added to the
// exponent field. x < -9.703 gives 0, x > 11.086 gives +inf, NaN gives 0x7fff.
half128 exp_cephes_f16(half128 input);

// e^x: n = floor(x log2 e), r = x - n ln 2 (ln 2 in two f16 parts), u =
// 1 + r log2 e clamped to [1, 2) with the excess d, 2^(u - 1) from the pow2
// tables, n added to the exponent field, times 1 + d. x >= 11.09 gives +inf
// and x <= -9.71 gives 0; NaN is not special-cased.
half128 exp_dn_clamp_f16(half128 input);

// e^x: n = trunc(x log2 e + 1/2) - (x log2 e + 1/2 < 0), r = x - n ln 2,
// y = r log2 e, u = 1 + y (formed from the fraction bits of y) for y >= 0 or
// y + 2 for y < 0 (then one less in the exponent unless u is a power of 2),
// 2^(u - 1) from the pow2 tables, exponent n added. calc_fp_special (EXP)
// handles +-0, the infinities and NaN; then x >= 11.09 gives +inf and
// x <= -9.71 gives 0.
half128 exp_f16(half128 input);

// 2^x: floor(x) from the fraction bits of |x|, 2^f for the fraction from the
// pow2 tables (on 1 + f, or 2 - f for x < 0), its exponent plus floor(x). A
// biased exponent >= 31 gives +inf and <= 0 gives 0x7fff; then x >= 15.99
// gives +inf and x <= -14 gives 0; calc_fp_special (POW, base 2) last.
half128 pow2_f16(half128 input);

// log2 x the cephes way in f16: x = m 2^e with m in [1/2, 1), t = m - 1 or
// 2m - 1 (m < 0.707), log1p(t) = t - t^2/2 + t^3 P(t) with a degree-8 P,
// times log2 e as 1 + 0.4426, plus e. calc_fp_special (LOG) gives -inf for
// +-0 and denormals, NaN for x < 0 and NaN, +inf for +inf.
half128 log2_cephes_f16(half128 input);

// ln x = log2_cephes_f16(x) times ln 2 (in f16).
half128 log_f16(half128 input);

// x^y = pow2_f16(y log2_cephes_f16(|x|)) for integer y (y = floor(y) by a
// saturating conversion, so not for |y| > 32767), of x itself otherwise;
// then __tpc_mx_pow_end_f16.
half128 pow_f16(half128 base, half128 exp);

// pow_f16 in f32: |x| (for integer y, by nearbyint) and y converted to f32,
// v_pow2_f32(y v_log2_f32(|x|)) on each half, converted back to f16; then
// __tpc_mx_pow_end_f16.
half128 pow_accurate_f16(half128 base, half128 exp);

// e^x of every f8_143 value from lookup table 290.
minifloat256 fast_exp_hf8(minifloat256 val);

// The same from lookup table 294 (without the implicit scale of table 290).
minifloat256 fast_exp_no_implicit_scale_hf8(minifloat256 val);

#endif // __gaudi2__
