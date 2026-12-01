// v_f32_reduce_x2_add, v_f32_reduce_x2_nolut_add over 1024 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: mixed magnitudes, cancellation, NaN, infinities, denormals,
// +-0, overflow and products near 1.
// The second vector is row (row + 512) % 1024 of another kind.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 1024
// DIFFTEST: in  f32 64 1024
// DIFFTEST: in  u8 256 1024
// DIFFTEST: out f32 64 1024 4
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor uni, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 1024; r++) {
    c[1] = r;
    const float64 x = make_f32(v_u32_ld_tnsr_b(c, bits), v_f32_ld_tnsr_b(c, uni), r & 15, r >> 4);
    c[1] = (r + 512) & 1023;
    const float64 y = make_f32(v_u32_ld_tnsr_b(c, bits), v_f32_ld_tnsr_b(c, uni), (r + 5) & 15, 63 - (r >> 4));
    const float128 s = v_f32_reduce_x2_add(x, y);
    const float128 n = v_f32_reduce_x2_nolut_add(x, y);
    o[1] = r;
    o[2] = 0; v_f32_st_tnsr(o, out, s.v1);
    o[2] = 1; v_f32_st_tnsr(o, out, s.v2);
    o[2] = 2; v_f32_st_tnsr(o, out, n.v1);
    o[2] = 3; v_f32_st_tnsr(o, out, n.v2);
  }
}
