// fp8_quant_bf16 in OCP E4M3FN (largest 448) with power-of-two scales stored
// as e8m0fnu, as DeepSeek-V3.1 and later quantize activations (scale format
// "ue8m0"): per group of 128 channels the scale 2^ceil(log2(max|x| / 448)), x
// times its reciprocal (exact) with its sign kept, and e4m3fn from two fp8
// conversions. Two groups make one 256-lane vector of codes; the 56 scales of
// a token are gathered by lane and stored together. Hidden size 7168; one
// token per member.
//
// BENCH: arch gaudi2
// BENCH: in  bf16 7168 64 range=-8,8
// BENCH: out u8   7168 64
// BENCH: out u8   64   64
// BENCH: index-space 1 64

#include "compat.h"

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
      const short128 ca = mx_scale_ceil_bf16(v_bf16_reduce_max(v_bf16_abs_b(y.v1)), 448.0f);
      const short128 cb = mx_scale_ceil_bf16(v_bf16_reduce_max(v_bf16_abs_b(y.v2)), 448.0f);
      y.v1 = quantize(y.v1, ca);
      y.v2 = quantize(y.v2, cb);
      c[0] = i;
      v_u8_st_tnsr(c, q, convert_bf16_to_e4m3fn(y));
      const short group = i / 128;
      group_scales = v_i16_sel_eq_i16_b(lane, group, ca, group_scales);
      group_scales = v_i16_sel_eq_i16_b(lane, (short)(group + 1), cb, group_scales);
    }
    const ushort256 both = {as_ushort128(group_scales), 0};
    v_u8_st_tnsr(s, scales, convert_ushort256_to_uchar256(both, SW_LINEAR));
  }
}
