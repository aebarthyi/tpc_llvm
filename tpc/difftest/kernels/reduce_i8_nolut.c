// v_i8_reduce_nolut_min, v_i8_reduce_nolut_max, v_u8_reduce_nolut_min,
// v_u8_reduce_nolut_max over 2048 vectors:
// 8 kinds of values (row & 7) with the special lane k = row >> 3 at
// every lane: -128, 127, 0 or 255 as the one extreme, all lanes equal and
// the lane id.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 2048
// DIFFTEST: in  u8 256 2048
// DIFFTEST: out u8 256 2048 4
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor bytes, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const uchar256 u = make_8(v_u8_ld_tnsr_b(c, bits), r & 7, r >> 3);
    const char256 x = as_char256(u);
    o[1] = r;
    o[2] = 0; v_i8_st_tnsr(o, out, v_i8_reduce_nolut_min(x));
    o[2] = 1; v_i8_st_tnsr(o, out, v_i8_reduce_nolut_max(x));
    o[2] = 2; v_u8_st_tnsr(o, out, v_u8_reduce_nolut_min(u));
    o[2] = 3; v_u8_st_tnsr(o, out, v_u8_reduce_nolut_max(u));
  }
}
