// v_u32_reduce_nolut_add over 1024 vectors and v_u16_reduce_nolut_add over
// 2048 vectors: 16 kinds of values (row & 15) with the special lane
// k = row >> 4 at every lane: 0, all ones, the signed extremes and sums
// that wrap.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 1024
// DIFFTEST: in  u16 128 2048
// DIFFTEST: out u32 64 1024
// DIFFTEST: out u16 128 2048
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits32, tensor bits16, tensor out32, tensor out16) {
  int5 c = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    if (r < 1024)
      v_u32_st_tnsr(c, out32, v_u32_reduce_nolut_add(make_32(v_u32_ld_tnsr_b(c, bits32), r & 15, r >> 4)));
    v_u16_st_tnsr(c, out16, v_u16_reduce_nolut_add(make_16(v_u16_ld_tnsr_b(c, bits16), r & 15, r >> 4)));
  }
}
