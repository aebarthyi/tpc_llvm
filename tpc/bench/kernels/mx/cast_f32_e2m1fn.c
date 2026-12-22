// f32 to e2m1fn (OCP FP4), round to nearest even, saturating at 6, two values
// a byte: seven compare-and-selects against the rounding midpoints and the
// sign per f32 vector, two narrowing conversions per 512 elements, a shift and
// an OR that put values 256-511 in the high nibbles, and one store that packs
// them all (SW_PCK_8_TO_4). The inputs include every midpoint and its
// neighbours, zeros of both signs, infinities and NaN.
//
// BENCH: arch gaudi2
// BENCH: in  f32 4096 128
// BENCH: out u8  2048 128
// BENCH: index-space 8 4

#include "compat.h"

#define ROWS 32

void main(tensor a, tensor packed) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  int5 p = 0;

  for (int x = start[0] * 512; x < end[0] * 512; x += 512) {
    p[0] = x / 2;
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      c[1] = p[1] = y;
      float256 lo, hi;
      c[0] = x;
      lo.v1 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 64;
      lo.v2 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 128;
      lo.v3 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 192;
      lo.v4 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 256;
      hi.v1 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 320;
      hi.v2 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 384;
      hi.v3 = v_f32_ld_tnsr_b(c, a);
      c[0] = x + 448;
      hi.v4 = v_f32_ld_tnsr_b(c, a);
      const uchar256 codes = as_uchar256(convert_f32_to_e2m1fn(lo)) | (as_uchar256(convert_f32_to_e2m1fn(hi)) << 4);
      v_u8_st_tnsr(p, packed, codes, SW_PACK | SW_PCK_8_TO_4);
    }
  }
}
