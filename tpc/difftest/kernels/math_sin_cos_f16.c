// sin_f16, sin_fast_f16, cos_f16 and cos_fast_f16.
// Every bit pattern: row r lane l of each output is f(r * 128 + l).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out f16 128 512
// DIFFTEST: out f16 128 512
// DIFFTEST: out f16 128 512
// DIFFTEST: out f16 128 512
// DIFFTEST: index-space 1 512

#include "math_inputs.h"

void main(tensor o_sin_f16, tensor o_sin_fast_f16, tensor o_cos_f16, tensor o_cos_fast_f16) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    const half128 x = as_half128(input_16(r));
    v_f16_st_tnsr(c, o_sin_f16, sin_f16(x));
    v_f16_st_tnsr(c, o_sin_fast_f16, sin_fast_f16(x));
    v_f16_st_tnsr(c, o_cos_f16, cos_f16(x));
    v_f16_st_tnsr(c, o_cos_fast_f16, cos_fast_f16(x));
  }
}
