// v_i32_reduce_nolut_noshuffle_add, v_i32_reduce_nolut_noshuffle_min,
// v_i32_reduce_nolut_noshuffle_max, v_u32_reduce_nolut_noshuffle_add over
// 1024 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: INT_MIN, INT_MAX, -1, 0, sums that wrap, and partial sums
// that saturate in one order but not in another.
// The maps are LUT maps, exact-partner maps or random bytes ((row >> 4) % 3).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 1024
// DIFFTEST: in  u8 256 1024
// DIFFTEST: out i32 64 1024 4
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 1024; r++) {
    c[1] = r;
    const uint64 u = make_32(v_u32_ld_tnsr_b(c, bits), r & 15, r >> 4);
    const int64 x = as_int64(u);
    shuffle_mask_results_t m;
    TEST_MAPS_32(m, (r >> 4) % 3, r, 1024, bytes)
    o[1] = r;
    o[2] = 0; v_i32_st_tnsr(o, out, v_i32_reduce_nolut_noshuffle_add(x, m));
    o[2] = 1; v_i32_st_tnsr(o, out, v_i32_reduce_nolut_noshuffle_min(x, m));
    o[2] = 2; v_i32_st_tnsr(o, out, v_i32_reduce_nolut_noshuffle_max(x, m));
    o[2] = 3; v_u32_st_tnsr(o, out, v_u32_reduce_nolut_noshuffle_add(u, m));
  }
}
