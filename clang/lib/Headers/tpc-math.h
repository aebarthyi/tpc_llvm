//===-- tpc-math.h - Math functions without the v_ prefix ---------*- C -*-===//
//
// Math functions without the v_ prefix: reciprocal, sqrt, rsqrt, sin, cos,
// tanh, sinh, cosh, erf, gelu, sigmoid, ceil, mod and div, in f32, bf16 and
// f16 (and tanh in i16).
//
// sin_f32, sin_fast_f32, cos_f32 and tanh_f32 are the v_ functions of
// tpc-special.h. reciprocal_f32, sqrt_f32, rsqrt_f32, rsqrt_fast_f32 and
// mod_f32 are not: they treat the special inputs with CALC_FP_SPECIAL (mod_f32
// also takes its quotient from reciprocal_f32), so zeros, denormals, NaNs and
// negative inputs give other results. Each one says how. The 16-bit
// functions look up coefficients of 16-bit LUTs (LOOKUP with SW_BV16) and
// evaluate a polynomial in the type itself, except div_bf16 and mod_bf16,
// which divide in f32 with v_reciprocal_f32. Included by tpc-special.h; the
// exponential, logarithm and power functions are in tpc-math-exp.h.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-math.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_MATH_H_INCLUDED)
#define TPC_MATH_H_INCLUDED

// 1/x from a quadratic on the mantissa; CALC_FP_SPECIAL gives +-inf for +-0
// and denormals, +-0 for +-inf, and +NaN for NaN. Unlike v_reciprocal_f32,
// the result is +0 (not -0) for x <= -2^126 and +NaN (not -NaN) for -NaN.
float64 reciprocal_f32(float64 input);

// 1/x from a 128-entry LUT of the mantissa (no interpolation); results whose
// magnitude would be below the smallest normal are 0.
bfloat128 reciprocal_bf16(bfloat128 input);
half128 reciprocal_f16(half128 input);
float64 custom_fast_reciprocal_f32(float64 input);
bfloat128 custom_fast_reciprocal_bf16(bfloat128 input);

// 1/x for x > 0: the inverse square root estimate 0x5f3759df - (bits >> 1),
// squared, then Newton steps y = y * (2 - x * y).
float64 positive_reciprocal_fast_f32(float64 input);

// From the estimate 0x7eeedc9b - bits: three Newton steps
// y = y * (2 - x * y), then y = y + y * (1 - x * y). 0 for x > 2^126, +inf
// for +-0.
float64 positive_reciprocal_accurate_f32(float64 input);
float64 reciprocal_cephes_fast_f32(float64 input);

// As reciprocal_cephes_fast_f32, with CALC_FP_SPECIAL for the special inputs
// and +0 for |x| >= FLT_MAX (also for +-inf).
float64 reciprocal_cephes_f32(float64 input);
float64 sqrt_f32(float64 input);
float64 rsqrt_f32(float64 input);

// rsqrt_f32 without the special values; the sign of x is ignored
// (rsqrt_fast_f32(-1) = 1), unlike in v_rsqrt_fast_f32.
float64 rsqrt_fast_f32(float64 input);

// The inverse square root estimate 0x5f3759df - (bits >> 1) and three Newton
// steps y = y + y * (0.5 - 0.5 * x * y * y). No special values.
float64 rsqrt_quake_f32(float64 input);

// sqrt(m) for m = the mantissa of x with the low exponent bit, from a 64-entry
// LUT, then the exponent + (e >> 1) (a logical shift of the 16-bit e).
bfloat128 sqrt_bf16(bfloat128 input);

// rsqrt(m) from a linear LUT interpolation, then the exponent - (e >> 1).
bfloat128 rsqrt_bf16(bfloat128 input);
half128 sqrt_f16(half128 input);
half128 rsqrt_f16(half128 input);

// A bf16 add of 8128 to the bits shifted right by one, as bf16 operations
// (Habana's library computes exactly this; it is not a square root
// estimate of the bit pattern).
bfloat128 sqrt_quake_bf16(bfloat128 input);

// The same code as the v_ functions of tpc-special.h.
float64 sin_f32(float64 input);
float64 sin_fast_f32(float64 input);
float64 cos_f32(float64 input);
float64 tanh_f32(float64 input);

// erf(x) = sign(x) * E(2|x|), E from the 64-interval-per-binade LUT 8 (laid
// out as the tanh LUT, so it is indexed with the tanh variant at 2|x|); E(t)
// is a quadratic times t for t < 1, 1 for t >= 8. NaN for NaN.
float64 erf_f32(float64 input);
half128 sin_fast_f16(half128 input);
half128 sin_f16(half128 input);
half128 cos_fast_f16(half128 input);
half128 cos_f16(half128 input);
bfloat128 sin_bf16(bfloat128 input);
bfloat128 cos_bf16(bfloat128 input);

// tanh(|x|) from the quadratic of its LUT interval, times |x| below 1; 1
// from 8 on; the sign of x; NaN for NaN.
half128 tanh_f16(half128 input);

// 0.5 + 0.5 * tanh_f16(x / 2).
half128 sigmoid_f16(half128 input);

// As tanh_f16 with the bf16 LUT, which gives 1 from 4 on; CALC_FP_SPECIAL
// for the special values.
bfloat128 tanh_bf16(bfloat128 input);

// Fixed-point tanh: the interval |x| >> shift, the offset |x| & mask, and
// the quadratic of the i16 tanh LUT with two MSACs that normalize by 2^n0 and
// 2^n1; negated for negative x.
short128 tanh_i16(short128 input, short tanhIntervalShift,
                  short tanhIntervalStartMask, char tanhMSAC0diffABToC,
                  char tanhMSAC1diffABToC);

// GELU from LUT 285/286 on the grid of 1/8: the grid point g = (x + 132) -
// 132, the entry (bits of x + 132) - 0x80, and the quadratic in x - g. 0
// below -4.03125, x above 3.90625.
half128 gelu_f16(half128 x);

// (e + 1/e) / 2 with e = exp(|x|) and reciprocal_f16; inf for |x| > 11.09.
half128 cosh_cephes_f16(half128 input);

// |x| <= 1: x + x^3 * q(x^2); above: sign(x) * (exp(|x|) / 2 - exp(-|x|) /
// 2); +-inf for |x| > 11.09.
half128 sinh_cephes_f16(half128 input);

// fmod with the sign of x: |x| - |y| * q, q = |x| * reciprocal_f32(|y|)
// rounded to nearest (CALC_FP_SPECIAL DIV for the special quotients), plus
// |y| if negative. NaN for NaN, x = +-inf or y = +-0; x for y = +-inf.
float64 mod_f32(float64 input_x, float64 input_y);

// x * (1/y) in f32 on both halves of the vector, rounded to bf16 to nearest.
// 1/y is v_reciprocal_f32 (not reciprocal_f32, which differs in the sign of
// zeros and NaNs). Habana computes 1/y with more instructions, which give the
// same value for every bf16 y.
bfloat128 div_bf16(bfloat128 x, bfloat128 y);

// As mod_f32 in bf16, with the quotient |x| / |y| of div_bf16 rounded down.
bfloat128 mod_bf16(bfloat128 input_x, bfloat128 input_y);
float64 ceil_f32(float64 input);
bfloat128 ceil_bf16(bfloat128 input);
half128 ceil_f16(half128 input);

#endif // __gaudi2__
