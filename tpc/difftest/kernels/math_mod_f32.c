// mod_f32(x, y). Rows 0..255: x of every exponent (the f32 rows of math_inputs.h)
// and random y in [-10, 10]; rows 256..511 the other way round; rows
// 512..575: x = the 64 special values (lane), y = special value r - 512,
// with every sign combination (v & 3) and x scaled by 1, 3, 0.75, 2^20
// (v >> 2); rows 576..607: x = the dense sweep of [-16, 16), y = (v - 8) *
// 0.75 (so y = 0 at v = 8); rows 608..639: random x and y scaled by 2^(10 *
// (j & 7) - 30) and 2^(10 * (j >> 3) - 20).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 1024 640
// DIFFTEST: in  f32 1024 640
// DIFFTEST: out f32 1024 640
// DIFFTEST: out f32 1024 640
// DIFFTEST: out f32 1024 640
// DIFFTEST: index-space 16 640

#include "math_inputs.h"

void main(tensor in_x, tensor in_y, tensor x_out, tensor y_out, tensor o_mod) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const float64 special = special_vec_f32();
  int5 c = 0;
  for (int r = start[1]; r < end[1]; r++) {
    c[1] = r;
    for (int v = start[0]; v < end[0]; v++) {
      c[0] = v * 64;
      const float64 rx = v_f32_ld_tnsr_b(c, in_x), ry = v_f32_ld_tnsr_b(c, in_y);
      float64 x, y;
      if (r < 256) {
        x = input_f32(r, v, rx, special);
        y = ry;
      } else if (r < 512) {
        x = rx;
        y = input_f32(r - 256, v, ry, special);
      } else if (r < 576) {
        const float scale[4] = {1.0f, 3.0f, 0.75f, 1048576.0f};
        x = as_float64(as_uint64(special) | ((unsigned)(v & 1) << 31)) * scale[v >> 2];
        y = as_float(special_f32(r - 512) | ((unsigned)((v >> 1) & 1) << 31));
      } else if (r < 608) {
        x = input_f32(r - 576 + 261, v, rx, special);
        y = (float)(v - 8) * 0.75f;
      } else {
        const int j = r - 608;
        x = rx * as_float((unsigned)(127 + 10 * (j & 7) - 30) << 23);
        y = ry * as_float((unsigned)(127 + 10 * (j >> 3) - 20) << 23);
      }
      v_f32_st_tnsr(c, x_out, x);
      v_f32_st_tnsr(c, y_out, y);
      v_f32_st_tnsr(c, o_mod, mod_f32(x, y));
    }
  }
}
