// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 256
// DIFFTEST: in  u8 256
// DIFFTEST: out i32 512 8
// DIFFTEST: out u8 256 3
// DIFFTEST: index-space 1
//
// The MX types of tpc-mx.h: casts of one value, and packing of e2m1fn. The
// fork converts every code and 512 floats by casts, Habana's compiler, which
// has no such types, by the library's vector functions, so this compares the
// two ways as well.
#include "../../bench/kernels/mx/compat.h"

// Codes of formats 0 (e4m3fn), 1 (e2m1fn) and 2 (e8m0fnu) to f32 and bf16.
static void decode(tensor out, uchar256 codes) {
#ifdef TPC_MX_H_INCLUDED
  for (int i = 0; i < 256; i++) {
    const unsigned char b = i;
    int5 c = {i, 0, 0, 0, 0};
    s_i32_st_g(gen_addr(c, out), as_int((float)as_e4m3fn(b)));
    c[1] = 1;
    s_i32_st_g(gen_addr(c, out), as_int((float)as_e2m1fn(b)));
    c[1] = 2;
    s_i32_st_g(gen_addr(c, out), as_int((float)as_e8m0fnu(b)));
    c[1] = 3;
    s_i32_st_g(gen_addr(c, out), as_ushort((bf16)as_e4m3fn(b)));
    c[1] = 4;
    s_i32_st_g(gen_addr(c, out), as_ushort((bf16)as_e2m1fn(b)));
    c[1] = 5;
    s_i32_st_g(gen_addr(c, out), as_ushort((bf16)as_e8m0fnu(b)));
  }
#else
#define ROW(R, V)                                                              \
  {                                                                            \
    const uint256 w = V;                                                       \
    v_u32_st_tnsr((int5){0, R}, out, w.v1);                                    \
    v_u32_st_tnsr((int5){64, R}, out, w.v2);                                   \
    v_u32_st_tnsr((int5){128, R}, out, w.v3);                                  \
    v_u32_st_tnsr((int5){192, R}, out, w.v4);                                  \
  }
#define F32(X) {as_uint64(X.v1), as_uint64(X.v2), as_uint64(X.v3), as_uint64(X.v4)}
  const float256 a = convert_e4m3fn_to_f32(codes), b = convert_e2m1fn_to_f32(codes),
                 s = convert_e8m0fnu_to_f32(codes);
  ROW(0, F32(a))
  ROW(1, F32(b))
  ROW(2, F32(s))
#define BF16(X)                                                                \
  {as_uint64(X.v1) >> 16, as_uint64(X.v2) >> 16, as_uint64(X.v3) >> 16, as_uint64(X.v4) >> 16}
  ROW(3, BF16(a))
  ROW(4, BF16(b))
  ROW(5, BF16(s))
#endif
}

// Multiples of 1/16 to 8, and those times 64: every rounding boundary of
// e2m1fn, and those of e4m3fn from 0.5 up.
static float grid(int i) { return (float)((i & 255) - 128) * (i < 256 ? 0.0625f : 4.0f); }

static void encode(tensor in, tensor out) {
#ifdef TPC_MX_H_INCLUDED
  for (int i = 0; i < 512; i++) {
    const float x = grid(i);
    s_i32_st_g(gen_addr((int5){i, 6}, out), as_uchar((__e4m3fn)x) | as_uchar((__e2m1fn)x) << 8);
    const float y = i < 256 ? s_f32_ld_g(gen_addr((int5){i}, in)) : 0.0f;
    s_i32_st_g(gen_addr((int5){i, 7}, out), as_uchar((__e4m3fn)y) | as_uchar((__e2m1fn)y) << 8);
  }
#else
  for (int h = 0; h < 512; h += 256) {
    const int64 l = as_int64(read_lane_id_4b_b());
    const float scale = h ? 4.0f : 0.0625f;
    float256 x, y = {0};
    x.v1 = v_convert_i32_to_f32_b(l - 128) * scale;
    x.v2 = v_convert_i32_to_f32_b(l - 64) * scale;
    x.v3 = v_convert_i32_to_f32_b(l) * scale;
    x.v4 = v_convert_i32_to_f32_b(l + 64) * scale;
    if (h == 0) {
      y.v1 = v_f32_ld_tnsr_b((int5){0}, in);
      y.v2 = v_f32_ld_tnsr_b((int5){64}, in);
      y.v3 = v_f32_ld_tnsr_b((int5){128}, in);
      y.v4 = v_f32_ld_tnsr_b((int5){192}, in);
    }
    for (int r = 6; r < 8; r++) {
      const float256 v = r == 6 ? x : y;
      const uint256 a = convert_uchar256_to_uint256(convert_f32_to_e4m3fn(v), SW_LINEAR);
      const uint256 b = convert_uchar256_to_uint256(convert_f32_to_e2m1fn(v), SW_LINEAR);
      v_u32_st_tnsr((int5){h, r}, out, a.v1 | b.v1 << 8);
      v_u32_st_tnsr((int5){h + 64, r}, out, a.v2 | b.v2 << 8);
      v_u32_st_tnsr((int5){h + 128, r}, out, a.v3 | b.v3 << 8);
      v_u32_st_tnsr((int5){h + 192, r}, out, a.v4 | b.v4 << 8);
    }
  }
#endif
}

void main(tensor in, tensor bytes, tensor out, tensor out8) {
  for (int r = 0; r < 8; r++)
    for (int i = 0; i < 512; i += 64) v_i32_st_tnsr((int5){i, r}, out, 0);
  decode(out, read_lane_id_1b_b());
  encode(in, out);

  // Packed codes apart and together again: the low nibbles, then all bytes.
  const e2m1fn512 packed = as_e2m1fn512(v_u8_ld_tnsr_b((int5){0}, bytes));
  const e2m1fn256 low = mx_unpack_low_e2m1fn(packed), high = mx_unpack_high_e2m1fn(packed);
  v_u8_st_tnsr((int5){0, 0}, out8, as_uchar256(low) & 15);
  v_u8_st_tnsr((int5){0, 1}, out8, as_uchar256(high) & 15);
  v_u8_st_tnsr((int5){0, 2}, out8, as_uchar256(mx_pack_e2m1fn(low, high)));
}
