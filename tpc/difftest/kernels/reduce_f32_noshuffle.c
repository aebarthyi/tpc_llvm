// v_f32_reduce_nolut_noshuffle_add, v_f32_reduce_nolut_noshuffle_mul,
// v_f32_reduce_nolut_noshuffle_min, v_f32_reduce_nolut_noshuffle_max over
// 1024 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: mixed magnitudes, cancellation, NaN, infinities, denormals,
// +-0, overflow and products near 1.
// The maps are LUT maps, exact-partner maps or random bytes ((row >> 4) % 3).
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
    shuffle_mask_results_t m;
    TEST_MAPS_32(m, (r >> 4) % 3, r, 1024, bytes)
    o[1] = r;
    o[2] = 0; v_f32_st_tnsr(o, out, v_f32_reduce_nolut_noshuffle_add(x, m));
    o[2] = 1; v_f32_st_tnsr(o, out, v_f32_reduce_nolut_noshuffle_mul(x, m));
    o[2] = 2; v_f32_st_tnsr(o, out, v_f32_reduce_nolut_noshuffle_min(x, m));
    o[2] = 3; v_f32_st_tnsr(o, out, v_f32_reduce_nolut_noshuffle_max(x, m));
  }
}
