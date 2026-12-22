//===-- tpc-mx.h - OCP microscaling formats ------------------------*- C -*-===//
//
// Conversions for the element and scale formats of the OCP Microscaling (MX)
// specification and of NVFP4, named as LLVM (APFloat, llvm.convert.*.
// arbitrary.fp) and MLIR name them:
//
//   e2m1fn   Float4E2M1FN   4 bits: 0, 0.5, 1, 1.5, 2, 3, 4, 6 and their
//                           negatives; no inf, no NaN
//   e8m0fnu  Float8E8M0FNU  8-bit scale 2^(c - 127), c = 0..254; 255 is NaN;
//                           no sign, no zero
//   e4m3fn   Float8E4M3FN   8 bits, largest 448, NaN S.1111.111, no inf (not
//                           gaudi2's fp8_143, whose largest value is 240)
//
// MXFP4 = e2m1fn elements with one e8m0fnu scale per 32; MXFP8 = e4m3fn with
// e8m0fnu per 32; NVFP4 = e2m1fn with one e4m3fn scale per 16 and an f32
// scale per tensor.
//
// Each format is a type, to store and convert but not to calculate with:
//   __e4m3fn, __e8m0fnu,       one value in a byte; an __e2m1fn is the low
//   __e2m1fn                   nibble, and the high one does not matter
//   e4m3fn256, e8m0fnu256,     256 of them in a vector, in element order
//   e2m1fn256
//   __e2m1fnx2, e2m1fn512      two e2m1fn to a byte, element 2i in the low
//                              nibble of byte i, as MXFP4 checkpoints store
//                              them; 512 in a vector
// (Only the vectors have plain names: kernels have functions called e4m3fn.)
// They have no arithmetic, comparisons or implicit conversions. A cast converts
// one value, (float)x or (__e4m3fn)y, between float or bf16 and __e4m3fn or
// __e2m1fn, and from __e8m0fnu; the functions below convert vectors. as_e4m3fn256(bytes),
// as_uchar256(codes) and the like take the bits as they are.
//
// Tensor accesses are of bytes: as_e4m3fn256(v_u8_ld_tnsr_b(c, t)). For packed
// e2m1fn they can unpack and pack, 512 values at a time, without a function:
//   x = v_u8_ld_tnsr_b(c, t, SW_UNPACK | SW_UNPCK_4_TO_8)   reads 256 bytes at
//       byte c[0]: as_e2m1fn256(x) holds values 0-255 and as_e2m1fn256(x >> 4)
//       values 256-511.
//   v_u8_st_tnsr(c, t, as_uchar256(lo) | as_uchar256(hi) << 4,
//                SW_PACK | SW_PCK_8_TO_4)   writes 256 bytes: values 0-255
//       from lo, 256-511 from hi, as the encoders return them (high nibble 0).
//
// Rounding is to nearest, ties to even; conversions to e2m1fn and e4m3fn
// saturate (to 6 and 448). NaN converts to e4m3fn 0x7f and to an e2m1fn zero
// of its sign; decoded NaNs are 0x7fffffff (f32) and 0x7fff (bf16). f32 and
// bf16 arithmetic on gaudi2 flushes subnormals to zero, so results that need
// it (a scale below about 2^-100) are flushed; the decoders alone are exact.
//
// The code is in the TPC function library (tpclib/library/tpc-mx.c), which the
// driver links into gaudi2 kernels.

#if defined(__gaudi2__) && !defined(TPC_MX_H_INCLUDED)
#define TPC_MX_H_INCLUDED

typedef __e4m3fn __attribute__((ext_vector_type(256))) e4m3fn256;
typedef __e8m0fnu __attribute__((ext_vector_type(256))) e8m0fnu256;
typedef __e2m1fn __attribute__((ext_vector_type(256))) e2m1fn256;
typedef __e2m1fnx2 __attribute__((ext_vector_type(256))) e2m1fn512;

// The bits of a value of the same size; as_uchar and as_uchar256 go back.
#define as_e4m3fn(x) __builtin_astype((x), __e4m3fn)
#define as_e8m0fnu(x) __builtin_astype((x), __e8m0fnu)
#define as_e2m1fn(x) __builtin_astype((x), __e2m1fn)
#define as_e2m1fnx2(x) __builtin_astype((x), __e2m1fnx2)
#define as_e4m3fn256(x) __builtin_astype((x), e4m3fn256)
#define as_e8m0fnu256(x) __builtin_astype((x), e8m0fnu256)
#define as_e2m1fn256(x) __builtin_astype((x), e2m1fn256)
#define as_e2m1fn512(x) __builtin_astype((x), e2m1fn512)

// Decoding: .v1 holds the first elements, as convert_* with SW_LINEAR does.
float256 convert_e2m1fn_to_f32(e2m1fn256 codes);
bfloat256 convert_e2m1fn_to_bf16(e2m1fn256 codes);
float256 convert_e4m3fn_to_f32(e4m3fn256 codes);
bfloat256 convert_e4m3fn_to_bf16(e4m3fn256 codes);
float256 convert_e8m0fnu_to_f32(e8m0fnu256 codes);
bfloat256 convert_e8m0fnu_to_bf16(e8m0fnu256 codes);

// Encoding.
e2m1fn256 convert_f32_to_e2m1fn(float256 x);
e2m1fn256 convert_bf16_to_e2m1fn(bfloat256 x);
e4m3fn256 convert_f32_to_e4m3fn(float256 x);
e4m3fn256 convert_bf16_to_e4m3fn(bfloat256 x);

// Packed e2m1fn in registers or local memory: elements 0-255 and 256-511 of x,
// and the reverse.
e2m1fn256 mx_unpack_low_e2m1fn(e2m1fn512 x);
e2m1fn256 mx_unpack_high_e2m1fn(e2m1fn512 x);
e2m1fn512 mx_pack_e2m1fn(e2m1fn256 low, e2m1fn256 high);

// Block scaling. A block is 32 consecutive elements: 32 lanes of a bf16
// vector (a dual group), half of an f32 vector.
//
// mx_absmax32_*: the largest magnitude of each block, in every lane of the
// block. A NaN in a block makes it NaN.
float64 mx_absmax32_f32(float64 x);
bfloat128 mx_absmax32_bf16(bfloat128 x);

// Several vectors' blocks reduced in one, in fewer operations than one
// reduction each; the scale codes and reciprocals of all the blocks are then
// computed once, on the result.
//   mx_absmax32x4_bf16   the 16 blocks of 32 of four vectors (25 operations
//                        against 44): lane i of dual group d holds the
//                        largest magnitude of block d of x(i & 3)
//   mx_absmax128x2_bf16  two vectors as one block each, as DeepSeek's 1 x 128
//                        activation groups: lane i holds max |x(i & 1)|
// mx_spread_*(m, j) puts lane j of each dual group in every lane of it: x(j)'s
// values back, each block's in all the lanes of its block.
bfloat128 mx_absmax32x4_bf16(bfloat128 x0, bfloat128 x1, bfloat128 x2, bfloat128 x3);
bfloat128 mx_absmax128x2_bf16(bfloat128 x0, bfloat128 x1);
short128 mx_spread_i16(short128 m, int j);
bfloat128 mx_spread_bf16(bfloat128 m, int j);

// Up to 128 per-block values (scale codes) of x4 vectors in block order:
// acc = mx_collect32x4_i16(acc, m, n) for the n-th x4 vector, n = 0..7 (its
// blocks are 16 n to 16 n + 15), then lane b of mx_order32x4_i16(acc) holds
// block b.
short128 mx_collect32x4_i16(short128 acc, short128 m, int n);
short128 mx_order32x4_i16(short128 acc);

// e8m0fnu scale codes from block maxima amax >= 0 (as from mx_absmax32_*),
// one per lane:
//   mx_scale_ceil_*   2^ceil(log2(amax / max)), the smallest power of two
//                     with amax / scale <= max (max = 6 for e2m1fn, 448 for
//                     e4m3fn; for bf16 its significand must fit in bf16).
//                     The rule the DeepSeek and SGLang quantizers use.
//   mx_scale_floor_*  2^(floor(log2(amax)) - emax), the OCP MX rule (emax = 2
//                     for e2m1fn, 8 for e4m3fn); amax / scale can exceed the
//                     element format and saturates.
// amax zero or subnormal gives code 0, inf or NaN gives 255 (NaN); codes are
// clamped to 0..254 otherwise.
int64 mx_scale_ceil_f32(float64 amax, float max);
int64 mx_scale_floor_f32(float64 amax, int emax);
short128 mx_scale_ceil_bf16(bfloat128 amax, float max);
short128 mx_scale_floor_bf16(bfloat128 amax, int emax);

// 2^(127 - code): multiplying by it divides by the scale, exactly while the
// result stays normal. Code 254 gives 2^-127, which f32 and bf16 arithmetic
// treat as zero; code 255 gives NaN.
float64 mx_scale_reciprocal_f32(int64 code);
bfloat128 mx_scale_reciprocal_bf16(short128 code);

// Lane i of the result is lane first + i / 32 of scales: the scales of 8
// blocks in lanes first..first + 7 (first <= 56) become one byte per element
// of 256 elements.
e8m0fnu256 mx_expand_scales32(e8m0fnu256 scales, int first);

// The scales of those 256 elements already decoded, in the order of
// convert_*: element i gets 2^(scales[first + i / 32] - 127), with
// convert_e8m0fnu_*'s cases for codes 0 and 255. first is a multiple of 8
// (first <= 56). Cheaper than convert_e8m0fnu_*(mx_expand_scales32(scales,
// first)), and the calls for first and first + 8 of a multiple of 16 share
// most of their work.
float256 mx_expand_scales32_f32(e8m0fnu256 scales, int first);
bfloat256 mx_expand_scales32_bf16(e8m0fnu256 scales, int first);

#endif // TPC_MX_H_INCLUDED
