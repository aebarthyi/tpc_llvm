// v_f8_reduce_min, v_f8_reduce_max, v_f8_reduce_nolut_min,
// v_f8_reduce_nolut_max over 2048 vectors:
// 8 kinds of values (row & 7) with the special lane k = row >> 3 at
// every lane: over the rows every byte value is the special lane's value
// among positive and among negative values; also +-0 and the largest
// encodings 0x7f and 0xff.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 2048
// DIFFTEST: out u8 256 2048 4
// DIFFTEST: index-space 1

#include "reduce_test.h"

void main(tensor bits, tensor out) {
  int5 c = 0, o = 0;
  for (int r = 0; r < 2048; r++) {
    c[1] = r;
    const uchar256 u = make_fp8(v_u8_ld_tnsr_b(c, bits), r & 7, r >> 3);
    const minifloat256 f = (minifloat256)u;
    o[1] = r;
    o[2] = 0; v_u8_st_tnsr(o, out, (uchar256)v_f8_reduce_min(f));
    o[2] = 1; v_u8_st_tnsr(o, out, (uchar256)v_f8_reduce_max(f));
    o[2] = 2; v_u8_st_tnsr(o, out, (uchar256)v_f8_reduce_nolut_min(f));
    o[2] = 3; v_u8_st_tnsr(o, out, (uchar256)v_f8_reduce_nolut_max(f));
  }
}
