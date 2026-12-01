// mod_bf16(x, y) and div_bf16(x, y). Rows 0..511: every x bit pattern
// (row * 128 + lane), random y in [-10, 10]; rows 512..1023 the other way
// round; rows 1024..1151: x = the 64 special values (lane & 63, negative
// from lane 64), y = special value (r - 1024) & 63, negative from row 1088;
// rows 1152..1215: random x and y scaled by 2^(8 * (j & 7) - 24) and
// 2^(8 * (j >> 3) - 24).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  bf16 128 1216
// DIFFTEST: in  bf16 128 1216
// DIFFTEST: out bf16 128 1216
// DIFFTEST: out bf16 128 1216
// DIFFTEST: out bf16 128 1216
// DIFFTEST: out bf16 128 1216
// DIFFTEST: index-space 1 1216

#include "math_inputs.h"

void main(tensor in_x, tensor in_y, tensor x_out, tensor y_out, tensor o_mod,
          tensor o_div) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const ushort128 special = special_vec_bf16();
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    const bfloat128 rx = v_bf16_ld_tnsr_b(c, in_x), ry = v_bf16_ld_tnsr_b(c, in_y);
    bfloat128 x, y;
    if (r < 512) {
      x = as_bfloat128(input_16(r));
      y = ry;
    } else if (r < 1024) {
      x = rx;
      y = as_bfloat128(input_16(r - 512));
    } else if (r < 1152) {
      const int k = (r - 1024) & 63;
      x = as_bfloat128(special);
      y = as_bfloat128((ushort128)(unsigned short)(special_bf16(k) |
                                                   (r >= 1088 ? 0x8000 : 0)));
    } else {
      const int j = r - 1152;
      x = rx * as_bf16((unsigned short)((127 + 8 * (j & 7) - 24) << 7));
      y = ry * as_bf16((unsigned short)((127 + 8 * (j >> 3) - 24) << 7));
    }
    v_bf16_st_tnsr(c, x_out, x);
    v_bf16_st_tnsr(c, y_out, y);
    v_bf16_st_tnsr(c, o_mod, mod_bf16(x, y));
    v_bf16_st_tnsr(c, o_div, div_bf16(x, y));
  }
}
