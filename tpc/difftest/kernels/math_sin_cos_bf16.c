// sin_bf16 and cos_bf16.
// Every bit pattern: row r lane l of each output is f(r * 128 + l).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out bf16 128 512
// DIFFTEST: out bf16 128 512
// DIFFTEST: index-space 1 512

#include "math_inputs.h"

void main(tensor o_sin_bf16, tensor o_cos_bf16) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    const bfloat128 x = as_bfloat128(input_16(r));
    v_bf16_st_tnsr(c, o_sin_bf16, sin_bf16(x));
    v_bf16_st_tnsr(c, o_cos_bf16, cos_bf16(x));
  }
}
