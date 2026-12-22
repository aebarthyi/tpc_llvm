// MXFP4 quantization of bf16 activations, the input side of an MXFP4 matmul:
// per block of 32 channels the largest magnitude, its e8m0fnu scale
// 2^ceil(log2(amax / 6)) (the DeepSeek and SGLang rule), x times 2^(127 -
// scale) (exact) with its sign kept, e2m1fn by compare-and-select, and a store
// that packs 512 values into 256 bytes. The 16 blocks of 512 channels are
// reduced together into one vector (mx_absmax32x4_bf16), whose scales and
// reciprocals are computed once; the 224 block scales of a token are
// collected with one select per 512 channels, put in block order and stored
// together. Hidden size 7168; one token per member; blocks span 2^-7 to 2^5
// in magnitude.
//
// BENCH: arch gaudi2
// BENCH: in  bf16 7168 64
// BENCH: out u8   3584 64
// BENCH: out u8   224  64
// BENCH: index-space 1 64

#include "compat.h"

#ifndef SCALE
#define SCALE(amax) mx_scale_ceil_bf16(amax, 6.0f)
#endif

static inline bfloat128 quantize(bfloat128 x, bfloat128 reciprocal) {
  const bfloat128 q = x * reciprocal;
  return as_bfloat128(as_ushort128(q) | (as_ushort128(x) & 0x8000));
}

void main(tensor x, tensor q, tensor scales) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int hidden = get_dim_size(x, 0);
  int5 c = 0;
  int5 p = 0;

  for (int t = start[1]; t < end[1]; t++) {
    c[1] = p[1] = t;
    short128 sl = 0;
    short128 sh = 0;
    for (int i = 0; i < hidden; i += 512) {
      bfloat256 lo, hi;
      c[0] = i;
      lo.v1 = v_bf16_ld_tnsr_b(c, x);
      c[0] = i + 128;
      lo.v2 = v_bf16_ld_tnsr_b(c, x);
      c[0] = i + 256;
      hi.v1 = v_bf16_ld_tnsr_b(c, x);
      c[0] = i + 384;
      hi.v2 = v_bf16_ld_tnsr_b(c, x);
      const short128 code = SCALE(mx_absmax32x4_bf16(lo.v1, lo.v2, hi.v1, hi.v2));
      const bfloat128 r = mx_scale_reciprocal_bf16(code);
      lo.v1 = quantize(lo.v1, mx_spread_bf16(r, 0));
      lo.v2 = quantize(lo.v2, mx_spread_bf16(r, 1));
      hi.v1 = quantize(hi.v1, mx_spread_bf16(r, 2));
      hi.v2 = quantize(hi.v2, mx_spread_bf16(r, 3));
      const int n = i / 512;
      sl = mx_collect32x4_i16(sl, code, n);
      sh = mx_collect32x4_i16(sh, code, n - 8);
      p[0] = i / 2;
      v_u8_st_tnsr(p, q, as_uchar256(convert_bf16_to_e2m1fn(lo)) | (as_uchar256(convert_bf16_to_e2m1fn(hi)) << 4),
                   SW_PACK | SW_PCK_8_TO_4);
    }
    const ushort256 both = {as_ushort128(mx_order32x4_i16(sl)), as_ushort128(mx_order32x4_i16(sh))};
    p[0] = 0;
    v_u8_st_tnsr(p, scales, convert_ushort256_to_uchar256(both, SW_LINEAR));
  }
}
