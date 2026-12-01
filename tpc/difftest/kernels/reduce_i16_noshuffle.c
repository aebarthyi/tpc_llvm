// v_i16_reduce_nolut_noshuffle_add, v_i16_reduce_nolut_noshuffle_min,
// v_i16_reduce_nolut_noshuffle_max, v_u16_reduce_nolut_noshuffle_add over
// 2048 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: SHRT_MIN, SHRT_MAX, -1, 0 and sums that wrap.
// The maps are LUT maps, exact-partner maps or random bytes ((row >> 4) % 3).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128 2048
// DIFFTEST: in  u8 256 2048
// DIFFTEST: out i16 128 2048 4
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const ushort128 u = make_16(v_u16_ld_tnsr_b(c, bits), r & 15, r >> 4);
    const short128 x = as_short128(u);
    shuffle_mask_results_t m;
    TEST_MAPS_16(m, (r >> 4) % 3, r, 2048, bytes)
    o[1] = r;
    o[2] = 0; v_i16_st_tnsr(o, out, v_i16_reduce_nolut_noshuffle_add(x, m));
    o[2] = 1; v_i16_st_tnsr(o, out, v_i16_reduce_nolut_noshuffle_min(x, m));
    o[2] = 2; v_i16_st_tnsr(o, out, v_i16_reduce_nolut_noshuffle_max(x, m));
    o[2] = 3; v_u16_st_tnsr(o, out, v_u16_reduce_nolut_noshuffle_add(u, m));
  }
}
