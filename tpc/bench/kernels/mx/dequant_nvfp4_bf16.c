// NVFP4 weights to bf16: e2m1fn values two per byte, one e4m3fn scale per 16
// along K and one f32 scale for the tensor. In f32, per 256 elements: the
// table decode, the 16 scales spread to their elements (a dual-group copy and
// a shuffle) and decoded as e4m3fn (whose codes 0x78-0x7e need a second fp8
// conversion), two multiplications per vector, the sign put back, and a
// conversion to bf16 that rounds to nearest even.
//
// BENCH: arch gaudi2
// BENCH: in  u8   2048 256
// BENCH: in  u8   256  256 range=32,126
// BENCH: out bf16 4096 256
// BENCH: scalar f32 0.0123
// BENCH: index-space 8 8

#include "compat.h"

#define ROWS 32

static inline float64 scaled(float64 w, float64 s, float g) {
  return as_float64(as_uint64(w * s * g) | (as_uint64(w) & 0x80000000));
}

// Lane i of the result is lane first + i / 16 of s.
static inline e4m3fn256 expand16(uchar256 s, int first) {
  const uchar256 all = v_u8_mov_dual_group_all_b(s, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), s, 1, 0);
  return as_e4m3fn256(
      v_u8_shuffle_b(all, ((read_lane_id_1b_b() >> 4) + (unsigned char)first) | 0x80, 0, (uchar256)0));
}

static inline void dequant(tensor out, int5 o, e2m1fn256 codes, e4m3fn256 scales, float g) {
  const float256 w = convert_e2m1fn_to_f32(codes);
  const float256 s = convert_e4m3fn_to_f32(scales);
  float256 r;
  r.v1 = scaled(w.v1, s.v1, g);
  r.v2 = scaled(w.v2, s.v2, g);
  r.v3 = scaled(w.v3, s.v3, g);
  r.v4 = scaled(w.v4, s.v4, g);
  const bfloat256 b = convert_float256_to_bfloat256(r, SW_RHNE | SW_LINEAR);
  v_bf16_st_tnsr(o, out, b.v1);
  o[0] += 128;
  v_bf16_st_tnsr(o, out, b.v2);
}

void main(tensor packed, tensor scales, tensor out, float global_scale) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 p = 0;
  int5 c = 0;
  int5 o = 0;

  for (int x = start[0] * 512; x < end[0] * 512; x += 512) {
    p[0] = x / 2;
    c[0] = x / 16;
    for (int y = start[1] * ROWS; y < end[1] * ROWS; y++) {
      p[1] = c[1] = o[1] = y;
      const uchar256 codes = v_u8_ld_tnsr_b(p, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
      const uchar256 s = v_u8_ld_tnsr_b(c, scales);
      o[0] = x;
      dequant(out, o, as_e2m1fn256(codes), expand16(s, 0), global_scale);
      o[0] = x + 256;
      dequant(out, o, as_e2m1fn256(codes >> 4), expand16(s, 16), global_scale);
    }
  }
}
