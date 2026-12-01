// sin_f32, sin_fast_f32, cos_f32, tanh_f32 and erf_f32 (the f32 rows reach
// 2^127, beyond the range sin/cos reduce, and the dense rows step 1/1024 over
// [-16, 16)).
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
// DIFFTEST: index-space 16 305

#include "math_inputs.h"

void main(tensor in, tensor x_out, tensor o_sin_f32, tensor o_sin_fast_f32, tensor o_cos_f32, tensor o_tanh_f32, tensor o_erf_f32) {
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
      v_f32_st_tnsr(c, o_sin_f32, sin_f32(x));
      v_f32_st_tnsr(c, o_sin_fast_f32, sin_fast_f32(x));
      v_f32_st_tnsr(c, o_cos_f32, cos_f32(x));
      v_f32_st_tnsr(c, o_tanh_f32, tanh_f32(x));
      v_f32_st_tnsr(c, o_erf_f32, erf_f32(x));
    }
  }
}
