// MXFP4 quantization of bf16 activations, the input side of an MXFP4 matmul:
// per block of 32 channels the largest magnitude (a group swap and four
// shuffle-and-max steps in the block's dual group), its e8m0fnu scale
// 2^ceil(log2(amax / 6)) (the DeepSeek and SGLang rule), x times 2^(127 -
// scale) (exact) with its sign kept, e2m1fn by compare-and-select, and a store
// that packs 512 values into 256 bytes. The 224 block scales of a token are
// gathered by lane and stored together. Hidden size 7168; one token per
// member; blocks span 2^-7 to 2^5 in magnitude.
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

// Block b of the 128 lanes of code into lane n of sl (n < 128) or sh.
#define GATHER(code, b, n)                                                     \
  {                                                                            \
    const short128 t_ = v_i16_mov_dual_group_all_b(code, 0xFFFFFFFF, b, b, b, b, \
                                                   MkWrA(3, 3, 3, 3), code, 1, 0); \
    sl = v_i16_sel_eq_i16_b(lane, (short)(n), t_, sl);                         \
    sh = v_i16_sel_eq_i16_b(lane, (short)((n) - 128), t_, sh);                 \
  }

static inline bfloat128 quantize(bfloat128 x, short128 code) {
  const bfloat128 q = x * mx_scale_reciprocal_bf16(code);
  return as_bfloat128(as_ushort128(q) | (as_ushort128(x) & 0x8000));
}

void main(tensor x, tensor q, tensor scales) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int hidden = get_dim_size(x, 0);
  const short128 lane = as_short128(read_lane_id_2b_b());
  int5 c = 0;
  int5 p = 0;

  for (int t = start[1]; t < end[1]; t++) {
    c[1] = p[1] = t;
    short128 sl = 0;
    short128 sh = 0;
    for (int i = 0; i < hidden; i += 512) {
      bfloat256 lo, hi;
      short128 code;
      const int b = i / 32;
      c[0] = i;
      lo.v1 = v_bf16_ld_tnsr_b(c, x);
      code = SCALE(mx_absmax32_bf16(lo.v1));
      lo.v1 = quantize(lo.v1, code);
      GATHER(code, 0, b) GATHER(code, 1, b + 1) GATHER(code, 2, b + 2) GATHER(code, 3, b + 3)
      c[0] = i + 128;
      lo.v2 = v_bf16_ld_tnsr_b(c, x);
      code = SCALE(mx_absmax32_bf16(lo.v2));
      lo.v2 = quantize(lo.v2, code);
      GATHER(code, 0, b + 4) GATHER(code, 1, b + 5) GATHER(code, 2, b + 6) GATHER(code, 3, b + 7)
      c[0] = i + 256;
      hi.v1 = v_bf16_ld_tnsr_b(c, x);
      code = SCALE(mx_absmax32_bf16(hi.v1));
      hi.v1 = quantize(hi.v1, code);
      GATHER(code, 0, b + 8) GATHER(code, 1, b + 9) GATHER(code, 2, b + 10) GATHER(code, 3, b + 11)
      c[0] = i + 384;
      hi.v2 = v_bf16_ld_tnsr_b(c, x);
      code = SCALE(mx_absmax32_bf16(hi.v2));
      hi.v2 = quantize(hi.v2, code);
      GATHER(code, 0, b + 12) GATHER(code, 1, b + 13) GATHER(code, 2, b + 14) GATHER(code, 3, b + 15)
      p[0] = i / 2;
      v_u8_st_tnsr(p, q, convert_bf16_to_e2m1fn(lo) | (convert_bf16_to_e2m1fn(hi) << 4),
                   SW_PACK | SW_PCK_8_TO_4);
    }
    const ushort256 both = {as_ushort128(sl), as_ushort128(sh)};
    p[0] = 0;
    v_u8_st_tnsr(p, scales, convert_ushort256_to_uchar256(both, SW_LINEAR));
  }
}
