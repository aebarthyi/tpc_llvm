// v_bf16_reduce_to_f32_nolut_add over 2048 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: mixed magnitudes, cancellation, sums that need more than 8
// bits, NaN, infinities, denormals, +-0 and overflow.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128 2048
// DIFFTEST: in  bf16 128 2048
// DIFFTEST: out f32 64 2048
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor uni, tensor out) {
  int5 c = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const bfloat128 x = make_bf16(v_u16_ld_tnsr_b(c, bits), v_bf16_ld_tnsr_b(c, uni), r & 15, r >> 4);
    v_f32_st_tnsr(c, out, v_bf16_reduce_to_f32_nolut_add(x));
  }
}
