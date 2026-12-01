// v_f16_reduce_nolut_noshuffle_add, v_f16_reduce_nolut_noshuffle_min,
// v_f16_reduce_nolut_noshuffle_max over 2048 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: mixed magnitudes, cancellation, sums that need more than 11
// bits, NaN, infinities, denormals, +-0 and overflow.
// The maps are LUT maps, exact-partner maps or random bytes ((row >> 4) % 3).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128 2048
// DIFFTEST: in  f16 128 2048
// DIFFTEST: in  u8 256 2048
// DIFFTEST: out f16 128 2048 3
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor uni, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const half128 x = make_f16(v_u16_ld_tnsr_b(c, bits), v_f16_ld_tnsr_b(c, uni), r & 15, r >> 4);
    shuffle_mask_results_t m;
    TEST_MAPS_16(m, (r >> 4) % 3, r, 2048, bytes)
    o[1] = r;
    o[2] = 0; v_f16_st_tnsr(o, out, v_f16_reduce_nolut_noshuffle_add(x, m));
    o[2] = 1; v_f16_st_tnsr(o, out, v_f16_reduce_nolut_noshuffle_min(x, m));
    o[2] = 2; v_f16_st_tnsr(o, out, v_f16_reduce_nolut_noshuffle_max(x, m));
  }
}
