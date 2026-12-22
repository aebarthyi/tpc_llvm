// e4m3fn (OCP FP8 E4M3, largest 448: DeepSeek and Qwen FP8 weights, NVFP4
// scales) to bf16, as cast_e4m3fn_f32. gaudi2's fp8_143 is the same format up
// to 240 but takes exponent 15 as inf and NaN, so those codes convert with
// exponent 14 and get it back: per 256 elements the bytes put in conversion
// order (two dual group moves and two shuffles), five byte operations, two fp8
// conversions and two integer operations per bf16 vector, two bf16 stores.
// Every code occurs.
//
// BENCH: arch gaudi2
// BENCH: in  u8  4096 128
// BENCH: out bf16 4096 128
// BENCH: index-space 16 4

#include "compat.h"

#define ROWS 32

void main(tensor codes, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;

  for (int x = start[0] * 256; x < end[0] * 256; x += 256) {
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      c[1] = y;
      c[0] = x;
      const bfloat256 v = convert_e4m3fn_to_bf16(as_e4m3fn256(v_u8_ld_tnsr_b(c, codes)));
      v_bf16_st_tnsr(c, out, v.v1);
      c[0] = x + 128;
      v_bf16_st_tnsr(c, out, v.v2);
    }
  }
}
