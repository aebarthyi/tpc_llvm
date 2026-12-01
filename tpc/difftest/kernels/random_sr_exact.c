// The stochastic bf16 -> f8_152 conversions on inputs whose result does not
// depend on the random bits: row 0 special values (see random_sr_inputs.h); rows 1-4
// values exactly representable in f8_152 (2 mantissa bits, exponents of the
// normal range), both signs; rows 5-6 values below 2^-49 (bf16 exponent <= 78,
// also zeros and denormals), whose probability is 0 at every width; rows 7-8
// values from 65536 to the bf16 maximum (overflow: inf, or the f8_152 maximum
// with clipping). Every function converts every row.
// convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip is in
// random_sr_exact_linear_with_clip.c.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 256 4 range=14464,18272
// DIFFTEST: in  u16 256 2 range=0,10111
// DIFFTEST: in  u16 256 2 range=18304,32639
// DIFFTEST: out f8_152 256 9
// DIFFTEST: out f8_152 256 9
// DIFFTEST: out f8_152 256 9
// DIFFTEST: out f8_152 256 9
// DIFFTEST: out f8_152 256 9

#include "random_sr_inputs.h"

void main(tensor exact, tensor tiny, tensor huge, tensor o8, tensor o8clip,
          tensor o8linear, tensor o16, tensor o32) {
  int5 c = {0, 0, 0, 0, 0};
  for (int y = 0; y < 9; y++) {
    bfloat256 x;
    if (y == 0)
      x = sr_specials();
    else if (y < 5)
      x = sr_row(exact, y - 1, 0xFFE0);
    else if (y < 7)
      x = sr_row(tiny, y - 5, 0xFFFF);
    else
      x = sr_row(huge, y - 7, 0xFFFF);
    c[1] = y;
    v_h8_st_tnsr(c, o8, convert_bfloat256_to_minihalf256_stochastic_8bits(x));
    v_h8_st_tnsr(
        c, o8clip,
        convert_bfloat256_to_minihalf256_stochastic_8bits_with_clip(x));
    v_h8_st_tnsr(c, o8linear,
                 convert_bfloat256_to_minihalf256_stochastic_8bits_linear(x));
    v_h8_st_tnsr(c, o16, convert_bfloat256_to_minihalf256_stochastic_16bits(x));
    v_h8_st_tnsr(c, o32, convert_bfloat256_to_minihalf256_stochastic_32bits(x));
  }
}
