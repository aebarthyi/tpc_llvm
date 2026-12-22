// e4m3fn (OCP FP8 E4M3, largest 448: DeepSeek and Qwen FP8 weights, NVFP4
// scales) to f32. gaudi2's fp8_143 is the same format up to 240 but takes
// exponent 15 as inf and NaN, so those codes convert with exponent 14 and get
// it back: per 256 elements the bytes put in conversion order (three dual
// group rotations and four shuffles), five byte operations, two fp8
// conversions and two integer operations per f32 vector, four f32 stores.
// Every code occurs.
//
// BENCH: arch gaudi2
// BENCH: in  u8  4096 128
// BENCH: out f32 4096 128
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
      const float256 v = convert_e4m3fn_to_f32(as_e4m3fn256(v_u8_ld_tnsr_b(c, codes)));
      v_f32_st_tnsr(c, out, v.v1);
      c[0] = x + 64;
      v_f32_st_tnsr(c, out, v.v2);
      c[0] = x + 128;
      v_f32_st_tnsr(c, out, v.v3);
      c[0] = x + 192;
      v_f32_st_tnsr(c, out, v.v4);
    }
  }
}
