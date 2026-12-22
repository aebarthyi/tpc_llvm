// fp8_quant_bf16 in OCP E4M3FN (largest 448) with power-of-two scales stored
// as e8m0fnu, as DeepSeek-V3.1 and later quantize activations (scale format
// "ue8m0"): per group of 128 channels the scale 2^ceil(log2(max|x| / 448)), x
// times its reciprocal (exact) with its sign kept, and e4m3fn from two fp8
// conversions. Two groups make one 256-lane vector of codes; their maxima are
// reduced together (mx_absmax128x2_bf16), and their scales and reciprocals
// computed once. The 56 scales of a token are gathered by lane, one select
// per two groups, and stored together. Hidden size 7168; one token per
// member.
//
// BENCH: arch gaudi2
// BENCH: in  bf16 7168 64 range=-8,8
// BENCH: out u8   7168 64
// BENCH: out u8   64   64
// BENCH: index-space 1 64

#include "compat.h"

static inline bfloat128 quantize(bfloat128 x, bfloat128 reciprocal) {
  const bfloat128 q = x * reciprocal;
  return as_bfloat128(as_ushort128(q) | (as_ushort128(x) & 0x8000));
}

void main(tensor x, tensor q, tensor scales) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int hidden = get_dim_size(x, 0);
  const short128 pair = as_short128(read_lane_id_2b_b() >> 1);
  int5 c = 0;
  int5 s = 0;

  for (int t = start[1]; t < end[1]; t++) {
    c[1] = s[1] = t;
    short128 group_scales = 0;
    for (int i = 0; i < hidden; i += 256) {
      bfloat256 y;
      c[0] = i;
      y.v1 = v_bf16_ld_tnsr_b(c, x);
      c[0] = i + 128;
      y.v2 = v_bf16_ld_tnsr_b(c, x);
      const short128 code = mx_scale_ceil_bf16(mx_absmax128x2_bf16(y.v1, y.v2), 448.0f);
      const bfloat128 r = mx_scale_reciprocal_bf16(code);
      y.v1 = quantize(y.v1, mx_spread_bf16(r, 0));
      y.v2 = quantize(y.v2, mx_spread_bf16(r, 1));
      c[0] = i;
      v_u8_st_tnsr(c, q, as_uchar256(convert_bf16_to_e4m3fn(y)));
      group_scales = v_i16_sel_eq_i16_b(pair, (short)(i / 256), code, group_scales);
    }
    const ushort256 both = {as_ushort128(group_scales), 0};
    v_u8_st_tnsr(s, scales, convert_ushort256_to_uchar256(both, SW_LINEAR));
  }
}
