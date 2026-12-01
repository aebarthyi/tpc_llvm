// reciprocal_bf16, custom_fast_reciprocal_bf16, sqrt_bf16, rsqrt_bf16,
// sqrt_quake_bf16 and ceil_bf16.
// Every bit pattern: row r lane l of each output is f(r * 128 + l).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: index-space 1 512

#include "math_inputs.h"

void main(tensor o_reciprocal_bf16, tensor o_custom_fast_reciprocal_bf16, tensor o_sqrt_bf16, tensor o_rsqrt_bf16, tensor o_sqrt_quake_bf16, tensor o_ceil_bf16) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    const bfloat128 x = as_bfloat128(input_16(r));
    v_bf16_st_tnsr(c, o_reciprocal_bf16, reciprocal_bf16(x));
    v_bf16_st_tnsr(c, o_custom_fast_reciprocal_bf16, custom_fast_reciprocal_bf16(x));
    v_bf16_st_tnsr(c, o_sqrt_bf16, sqrt_bf16(x));
    v_bf16_st_tnsr(c, o_rsqrt_bf16, rsqrt_bf16(x));
    v_bf16_st_tnsr(c, o_sqrt_quake_bf16, sqrt_quake_bf16(x));
    v_bf16_st_tnsr(c, o_ceil_bf16, ceil_bf16(x));
  }
}
