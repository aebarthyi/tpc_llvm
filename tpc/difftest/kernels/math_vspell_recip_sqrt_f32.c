// Habana's un-prefixed f32 functions next to their v_ spellings: reciprocal, sqrt,
// rsqrt, rsqrt_fast.
// The difftest result checks the fork's v_ functions against Habana's; the
// outputs of the reference show how the two spellings differ in Habana.
// Inputs: see math_inputs.h (f32 rows); x_out is the input actually used.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: out f32 1024 305
// DIFFTEST: index-space 16 305

#include "math_inputs.h"

void main(tensor in, tensor x_out, tensor o_reciprocal_f32, tensor o_v_reciprocal_f32, tensor o_sqrt_f32, tensor o_v_sqrt_f32, tensor o_rsqrt_f32, tensor o_v_rsqrt_f32, tensor o_rsqrt_fast_f32, tensor o_v_rsqrt_fast_f32) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const float64 special = special_vec_f32();
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    for (int v = start[0]; v < end[0]; v++) {
      c[0] = v * 64;
      const float64 x = input_f32(r, v, v_f32_ld_tnsr_b(c, in), special);
      v_f32_st_tnsr(c, x_out, x);
      v_f32_st_tnsr(c, o_reciprocal_f32, reciprocal_f32(x));
      v_f32_st_tnsr(c, o_v_reciprocal_f32, v_reciprocal_f32(x));
      v_f32_st_tnsr(c, o_sqrt_f32, sqrt_f32(x));
      v_f32_st_tnsr(c, o_v_sqrt_f32, v_sqrt_f32(x));
      v_f32_st_tnsr(c, o_rsqrt_f32, rsqrt_f32(x));
      v_f32_st_tnsr(c, o_v_rsqrt_f32, v_rsqrt_f32(x));
      v_f32_st_tnsr(c, o_rsqrt_fast_f32, rsqrt_fast_f32(x));
      v_f32_st_tnsr(c, o_v_rsqrt_fast_f32, v_rsqrt_fast_f32(x));
    }
  }
}
