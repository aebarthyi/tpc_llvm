// v_bf16_reduce_nolut_add, v_bf16_reduce_nolut_min, v_bf16_reduce_nolut_max
// over 2048 vectors:
// 16 kinds of values (row & 15) with the special lane k = row >> 4 at
// every lane: mixed magnitudes, cancellation, sums that need more than 8
// bits, NaN, infinities, denormals, +-0 and overflow.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128 2048
// DIFFTEST: in  bf16 128 2048
// DIFFTEST: in  u8 256 2048
// DIFFTEST: out bf16 128 2048 3
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor uni, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const bfloat128 x = make_bf16(v_u16_ld_tnsr_b(c, bits), v_bf16_ld_tnsr_b(c, uni), r & 15, r >> 4);
    o[1] = r;
    o[2] = 0; v_bf16_st_tnsr(o, out, v_bf16_reduce_nolut_add(x));
    o[2] = 1; v_bf16_st_tnsr(o, out, v_bf16_reduce_nolut_min(x));
    o[2] = 2; v_bf16_st_tnsr(o, out, v_bf16_reduce_nolut_max(x));
  }
}
