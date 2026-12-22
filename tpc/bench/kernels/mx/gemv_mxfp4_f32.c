// control_gemv_f32 with MXFP4 weights: the 24 rows, K = 20480, against 8
// tokens' f32 activations, one output element per member. Per 512 weights an
// unpacking load and a load of their 16 scales; per 256 the table decode to
// f32, the f32 powers of two of their 8 scales spread to the elements
// (mx_expand_scales32_f32), four multiplications, and four activation loads
// into four MACs. The weights take 8.25 times less memory than in f32.
//
// BENCH: arch gaudi2
// BENCH: in  f32 20480 8 range=-2,2
// BENCH: in  u8  10240 24
// BENCH: in  u8  640   24 range=117,123
// BENCH: out f32 24 8
// BENCH: index-space 24 8

#include "compat.h"

static inline float64 dot256(tensor activation, int5 ac, e2m1fn256 codes, float256 s, float64 acc) {
  const float256 w = convert_e2m1fn_to_f32(codes);
  acc = v_f32_mac_b(w.v1 * s.v1, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v2 * s.v2, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v3 * s.v3, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  return v_f32_mac_b(w.v4 * s.v4, v_f32_ld_tnsr_b(ac, activation), acc);
}

void main(tensor activation, tensor packed, tensor scales, tensor output) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int token = start[1]; token < end[1]; ++token) {
    for (int row = start[0]; row < end[0]; ++row) {
      float64 accumulator = 0.0f;
      for (int k = 0; k < 20480; k += 512) {
        const int5 pc = {k / 2, row, 0, 0, 0};
        const int5 sc = {k / 32, row, 0, 0, 0};
        const uchar256 codes = v_u8_ld_tnsr_b(pc, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
        const e8m0fnu256 s = as_e8m0fnu256(v_u8_ld_tnsr_b(sc, scales));
        const int5 ac = {k, token, 0, 0, 0};
        const int5 ac2 = {k + 256, token, 0, 0, 0};
        accumulator = dot256(activation, ac, as_e2m1fn256(codes), mx_expand_scales32_f32(s, 0), accumulator);
        accumulator = dot256(activation, ac2, as_e2m1fn256(codes >> 4), mx_expand_scales32_f32(s, 8), accumulator);
      }
      const int5 oc = {row, token, 0, 0, 0};
      v_f32_st_tnsr_partial(oc, output, v_f32_reduce_add(accumulator), 0, 0);
    }
  }
}
