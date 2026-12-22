// MXFP4 weights to bf16, as an MoE layer dequantizes its experts for the
// matrix engine (gpt-oss, DeepSeek-V4 and Kimi K3 ship MXFP4 experts):
// e2m1fn values two per byte, one e8m0fnu scale per 32 along K. Per 512
// elements one unpacking load and one load of their 16 scales; per 256 the
// table decode to bf16, the bf16 powers of two of their 8 scales spread to
// the elements (mx_expand_scales32_bf16), two multiplications, the sign put
// back (TPC multiplication gives -0 * s = +0) and two stores.
//
// BENCH: arch gaudi2
// BENCH: in  u8   2048 256
// BENCH: in  u8   128  256 range=118,134
// BENCH: out bf16 4096 256
// BENCH: index-space 8 8

#include "compat.h"

#define ROWS 32

static inline bfloat128 scaled(bfloat128 w, bfloat128 s) {
  return as_bfloat128(as_ushort128(w * s) | (as_ushort128(w) & 0x8000));
}

static inline void dequant(tensor out, int5 o, e2m1fn256 codes, bfloat256 s) {
  const bfloat256 w = convert_e2m1fn_to_bf16(codes);
  v_bf16_st_tnsr(o, out, scaled(w.v1, s.v1));
  o[0] += 128;
  v_bf16_st_tnsr(o, out, scaled(w.v2, s.v2));
}

void main(tensor packed, tensor scales, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 p = 0;
  int5 c = 0;
  int5 o = 0;

  for (int x = start[0] * 512; x < end[0] * 512; x += 512) {
    p[0] = x / 2;
    c[0] = x / 32;
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      p[1] = c[1] = o[1] = y;
      const uchar256 codes = v_u8_ld_tnsr_b(p, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
      const e8m0fnu256 s = as_e8m0fnu256(v_u8_ld_tnsr_b(c, scales));
      o[0] = x;
      dequant(out, o, as_e2m1fn256(codes), mx_expand_scales32_bf16(s, 0));
      o[0] = x + 256;
      dequant(out, o, as_e2m1fn256(codes >> 4), mx_expand_scales32_bf16(s, 8));
    }
  }
}
