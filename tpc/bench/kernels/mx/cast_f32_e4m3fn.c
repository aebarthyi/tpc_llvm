// f32 to e4m3fn (OCP FP8 E4M3), round to nearest even, saturating at 448,
// NaN to 0x7f. Two fp8_143 conversions, of x and of x / 2 (exact): below 128
// the first is the code, from 128 up the second with its exponent raised by
// one. Inputs log-uniform over the whole range, with the midpoints between
// codes, subnormals, zeros, infinities and NaN.
//
// BENCH: arch gaudi2
// BENCH: in  f32 4096 128
// BENCH: out u8  4096 128
// BENCH: index-space 16 4

#include "compat.h"

#define ROWS 32

void main(tensor a, tensor codes) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;

  for (int x = start[0] * 256; x < end[0] * 256; x += 256) {
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      c[1] = y;
      float256 v;
      c[0] = x + 64;
      v.v2 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 128;
      v.v3 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 192;
      v.v4 = v_f32_ld_tnsr_b(c, a);
      c[0] = x;
      v.v1 = v_f32_ld_tnsr_b(c, a);
      v_u8_st_tnsr(c, codes, as_uchar256(convert_f32_to_e4m3fn(v)));
    }
  }
}
