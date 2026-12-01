//===-- tpc-random.h - Random numbers and stochastic rounding -----*- C -*-===//
//
// Random numbers: Philox2x32 counter-based generator helpers, a lane-varying
// float seed, and bf16 -> f8_152 (minihalf) conversions with stochastic
// rounding. Included by tpc-special.h.
//
// The Philox helpers are pure functions of their inputs. The conversions use
// the VPU LFSR: each CONVERT with SW_SR and each READ of LFSR advances it, so
// a result depends on how many of them ran before it, and in which order.
// Each conversion here issues them in the order of Habana's library: the SR
// CONVERT(s), then one READ of LFSR.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-random.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_RANDOM_H_INCLUDED)
#define TPC_RANDOM_H_INCLUDED

// philox_gen_seed_v64i32(key, index): one Philox2x32-10 word per lane. The
// counter is (lane + 64 * index, 0), the key key + counter * W; returns the
// first word of the counter after 10 rounds.
uint64 philox_gen_seed_v64i32(int key, int index);

// init_philox2x32_v128i32(seed): the counter to start update_philox2x32 from.
// Seven rounds on the counter (0, 1) with key seed; before round i + 1 the key
// grows by i * W, as in Habana's library (not by W as in Philox).
uint128 init_philox2x32_v128i32(uint64 seed);

// update_philox2x32_v128i32(seed, key_index, ctr): one Philox round on the
// 64-bit counter ctr + key_index (ctr.v1 the low word) with key
// seed + key_index * W. The carry into the high word is taken when
// ctr.v1 + key_index is not above ctr.v1, so also when key_index is 0, as in
// Habana's library. Returns the new (first, second) words.
uint128 update_philox2x32_v128i32(uint64 seed, uint64 key_index,
                                  uint128 v_ctr_init);

// gen_stage1_seed_v64f32(seed): a float per lane from a scalar seed (0 is
// taken as 1): the bits of 1 / ((lane + 419) * 1277) and'ed with those of
// 1 / ((seed + (seed & 63) * 4531) * 30803) (sign and top 7 exponent bits of
// the latter forced to 1), times 1.7512, times 2^(lane + 1).
float64 gen_stage1_seed_v64f32(int seed);

// bf16 -> f8_152 with stochastic rounding. The hardware SR conversion flushes
// to 0 an input that rounds to 0 to nearest (below 2^-17 in magnitude); for
// those the conversion rounds instead to the smallest denormal 2^-16 (with the
// input's sign) or to +0, comparing the input in units of 2^-16, scaled to 8,
// 16 or 32 bits, with random bits read from the LFSR. Other inputs (including
// NaN and infinities) get the hardware SR result; _with_clip converts with
// SW_CLIP_FP (finite inputs saturate to the largest f8_152 instead of inf).
// _linear converts in element order (SW_LINEAR); the others use the all-lanes
// element order of CONVERT, as Habana's compiler does.
//
// The 8-bit forms: round up when (mantissa | 0x80) >> (110 - exponent) is
// above a random byte.
minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits(bfloat256 input);
minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_with_clip(
    bfloat256 input);
minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_linear(
    bfloat256 input);
minihalf256 convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip(
    bfloat256 input);

// The 16-bit form: round up when (mantissa | 0x80) shifted left by
// exponent - 102 is above a random 16-bit number; both halves of the input
// use the same 128 numbers.
minihalf256 convert_bfloat256_to_minihalf256_stochastic_16bits(bfloat256 input);

// The 32-bit form: round up when (mantissa | 0x80) shifted left by
// exponent - 86 is above a random 32-bit number; all four quarters of the
// input use the same 64 numbers.
minihalf256 convert_bfloat256_to_minihalf256_stochastic_32bits(bfloat256 input);

#endif // __gaudi2__
