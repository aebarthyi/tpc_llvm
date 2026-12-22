// e2m1fn (OCP FP4, the element format of MXFP4 and NVFP4) to bf16, two values
// a byte as checkpoints store them. The tensor load unpacks 512 4-bit values
// (SW_UNPCK_4_TO_8: value i in the low nibble of lane i, 256 + i in the high
// one), a 16-entry table (one shuffle) maps each half to fp8, which converts
// to bf16: per 512 elements one 256-byte load, a shift, two ORs, two shuffles,
// two conversions and four bf16 stores.
//
// BENCH: arch gaudi2
// BENCH: in  u8   2048 128
// BENCH: out bf16 4096 128
// BENCH: index-space 8 4

#include "compat.h"

#define ROWS 32

void main(tensor packed, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 p = 0;
  int5 o = 0;

  for (int x = start[0] * 512; x < end[0] * 512; x += 512) {
    p[0] = x / 2;
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      p[1] = o[1] = y;
      const uchar256 codes = v_u8_ld_tnsr_b(p, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
      const bfloat256 lo = convert_e2m1fn_to_bf16(as_e2m1fn256(codes));
      const bfloat256 hi = convert_e2m1fn_to_bf16(as_e2m1fn256(codes >> 4));
      o[0] = x;
      v_bf16_st_tnsr(o, out, lo.v1);
      o[0] = x + 128;
      v_bf16_st_tnsr(o, out, lo.v2);
      o[0] = x + 256;
      v_bf16_st_tnsr(o, out, hi.v1);
      o[0] = x + 384;
      v_bf16_st_tnsr(o, out, hi.v2);
    }
  }
}
