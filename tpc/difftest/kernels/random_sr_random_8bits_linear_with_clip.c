// convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip
// on inputs whose result depends on the LFSR, one call per row so the LFSR
// advances between calls: rows 0-3 magnitudes from 2^-49 to 2^-14 (bf16
// exponent 78-113: the software path at every width, and the hardware SR near
// the f8_152 denormals); rows 4-7 any bit pattern; rows 8-9 the normal f8_152
// range, not representable; rows 10-11 magnitudes 2^15-2^16 (round up to inf
// or the maximum, or clip). Odd elements negative.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 256 4 range=9984,14464
// DIFFTEST: in  u16 256 4 range=0,65535
// DIFFTEST: in  u16 256 2 range=14464,18272
// DIFFTEST: in  u16 256 2 range=18176,18304
// DIFFTEST: out f8_152 256 12

#include "random_sr_inputs.h"

void main(tensor tiny, tensor any, tensor normal, tensor big, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  for (int y = 0; y < 12; y++) {
    bfloat256 x;
    if (y < 4)
      x = sr_row(tiny, y, 0xFFFF);
    else if (y < 8)
      x = sr_row(any, y - 4, 0xFFFF);
    else if (y < 10)
      x = sr_row(normal, y - 8, 0xFFFF);
    else
      x = sr_row(big, y - 10, 0xFFFF);
    c[1] = y;
    v_h8_st_tnsr(
        c, out,
        convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip(x));
  }
}
