// tanh_i16 on every i16 input, with constant parameters (shift 9, mask 511,
// norms -13/-12 and shift 3, mask 7, norms -1/-2) and with run-time parameters
// (the scalars: shift 8, mask 255, norms -10/-9; shift 12, mask 0xfff, norms
// -32/0; shift 0, mask 0, norms 0/-25).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out i16 128 512
// DIFFTEST: out i16 128 512
// DIFFTEST: out i16 128 512
// DIFFTEST: out i16 128 512
// DIFFTEST: out i16 128 512
// DIFFTEST: index-space 1 512
// DIFFTEST: scalar i32 8
// DIFFTEST: scalar i32 255
// DIFFTEST: scalar i32 -10
// DIFFTEST: scalar i32 -9
// DIFFTEST: scalar i32 12
// DIFFTEST: scalar i32 4095
// DIFFTEST: scalar i32 -32
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 -25

#include "math_inputs.h"

void main(tensor o1, tensor o2, tensor o3, tensor o4, tensor o5,
          int s1, int m1, int a1, int b1, int s2, int m2, int a2, int b2,
          int s3, int m3, int a3, int b3) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    const short128 x = as_short128(input_16(r));
    v_i16_st_tnsr(c, o1, tanh_i16(x, 9, 511, -13, -12));
    v_i16_st_tnsr(c, o2, tanh_i16(x, 3, 7, -1, -2));
    v_i16_st_tnsr(c, o3, tanh_i16(x, s1, m1, a1, b1));
    v_i16_st_tnsr(c, o4, tanh_i16(x, s2, m2, a2, b2));
    v_i16_st_tnsr(c, o5, tanh_i16(x, s3, m3, a3, b3));
  }
}
