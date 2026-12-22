//===-- tpc-mx.c - OCP microscaling formats: code of tpc-mx.h ------*- C -*-===//
//
// Part of the TPC function library (tpc-library-gaudi2.c). The code uses only
// intrinsics that Habana's compiler also has, so a kernel built with that
// compiler can include this file after defining __TPC_MX_FN as
// "static inline __attribute__((always_inline))" (tpc/bench/kernels/mx does,
// to compare the two compilers on the same code).
//
// Measured on the gaudi2 simulator: fp8_143 (E4M3 with bias 7) decodes like
// e4m3fn except for exponent 15 (e4m3fn 256..448 and NaN), which it takes as
// inf and NaN; f32 -> fp8_143 rounds to nearest even, overflows to inf (0x78)
// and turns every NaN into 0x7f.
//
//===----------------------------------------------------------------------===//

#ifndef __TPC_MX_FN
#define __TPC_MX_FN __attribute__((always_inline))
#endif

/////////////////////////////////// DECODING //////////////////////////////////////////////////////

// Element order. A conversion of 8-bit elements to 32-bit ones without
// SW_LINEAR is one instruction, and puts byte 4 l + q of its source in lane l
// of vector q; to 16-bit ones, byte 2 l + q. With SW_LINEAR it also takes 4
// UNPACKs and 8 dual group moves (2 and 6 to 16 bits), unless its source is a
// load. Moving byte 64 q + l to 4 l + q first costs three dual group rotations
// and four shuffles (__tpc_mx_order32), 128 q + l to 2 l + q two moves and two
// shuffles (__tpc_mx_order16). Each shuffle reads one group of its dual group
// in every lane, written or not (see __tpc_mx_control16).
#define __TPC_MX_WR_ALL MkWrA(3, 3, 3, 3)

__TPC_MX_FN uchar256 __tpc_mx_order32(uchar256 x) {
  const uchar256 p = read_lane_id_1b_b();
  const uchar256 d = p >> 6;
  // Byte 4 j + q of dual group d is byte l = 16 d + j of dual group q:
  // element l & 31 of group d >> 1, after a rotation by (q - d) & 3.
  const uchar256 index = (((d & 1) << 4) + ((p & 63) >> 2)) | ((d >> 1) << 5);
  const uchar256 rot = ((p & 3) - d) & 3;
  const uchar256 x1 = v_u8_mov_dual_group_all_b(x, 0xFFFFFFFF, 1, 2, 3, 0, __TPC_MX_WR_ALL, x, 1, 0);
  const uchar256 x2 = v_u8_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 3, 0, 1, __TPC_MX_WR_ALL, x, 1, 0);
  const uchar256 x3 = v_u8_mov_dual_group_all_b(x, 0xFFFFFFFF, 3, 0, 1, 2, __TPC_MX_WR_ALL, x, 1, 0);
  uchar256 r = v_u8_shuffle_b(x, v_u8_sel_eq_u8_b(rot, 0, index | 0x80, index), 0, (uchar256)0, 1, 0);
  r = v_u8_shuffle_b(x1, v_u8_sel_eq_u8_b(rot, 1, index | 0x80, index), 0, r, 1, 0);
  r = v_u8_shuffle_b(x2, v_u8_sel_eq_u8_b(rot, 2, index | 0x80, index), 0, r, 1, 0);
  return v_u8_shuffle_b(x3, v_u8_sel_eq_u8_b(rot, 3, index | 0x80, index), 0, r, 1, 0);
}

__TPC_MX_FN uchar256 __tpc_mx_order16(uchar256 x) {
  const uchar256 p = read_lane_id_1b_b();
  const uchar256 d = p >> 6;
  // Byte 2 j + q of dual group d is byte l = 32 d + j of dual group
  // 2 q + (d >> 1): element j of group d & 1.
  const uchar256 index = ((p & 63) >> 1) | ((d & 1) << 5);
  const uchar256 lo = v_u8_mov_dual_group_all_b(x, 0xFFFFFFFF, 0, 0, 1, 1, __TPC_MX_WR_ALL, x, 1, 0);
  const uchar256 hi = v_u8_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 2, 3, 3, __TPC_MX_WR_ALL, x, 1, 0);
  const uchar256 r = v_u8_shuffle_b(lo, v_u8_sel_eq_u8_b(p & 1, 0, index | 0x80, index), 0, (uchar256)0, 1, 0);
  return v_u8_shuffle_b(hi, v_u8_sel_eq_u8_b(p & 1, 1, index | 0x80, index), 0, r, 1, 0);
}

// fp8_143 code of each e2m1fn code: magnitude k = 0 -> 0, k = 1 (0.5) ->
// 0x30, k >= 2 -> 4 k + 48 (1.0 = 0x38 ... 6.0 = 0x4c); the sign moves from
// bit 3 to bit 7. Lane l holds the entry of code l & 15, so a shuffle with
// index code | 0x80 (bit 7 enables the lane, bits 0-5 pick a lane of the dual
// group) finds it whatever bits 4-6 of the code hold.
__TPC_MX_FN uchar256 __tpc_mx_e2m1fn_table(void) {
  const uchar256 lane = read_lane_id_1b_b();
  const uchar256 k = lane & 7;
  uchar256 t = (k << 2) + 48;
  t = v_u8_sel_eq_u8_b(k, 1, 0x30, t);
  t = v_u8_sel_eq_u8_b(k, 0, 0, t);
  return t | ((lane & 8) << 4);
}

__TPC_MX_FN minifloat256 __tpc_mx_e2m1fn_to_fp8(uchar256 codes) {
  return (minifloat256)v_u8_shuffle_b(__tpc_mx_e2m1fn_table(), codes | 0x80, 0, (uchar256)0);
}

__TPC_MX_FN float256 convert_e2m1fn_to_f32(e2m1fn256 codes) {
  return convert_minifloat256_to_float256(__tpc_mx_e2m1fn_to_fp8(__tpc_mx_order32(as_uchar256(codes))), 0);
}

__TPC_MX_FN bfloat256 convert_e2m1fn_to_bf16(e2m1fn256 codes) {
  return convert_minifloat256_to_bfloat256(__tpc_mx_e2m1fn_to_fp8(__tpc_mx_order16(as_uchar256(codes))), 0);
}

// e4m3fn codes with exponent 15 and a value (0x78-0x7e, 0xf8-0xfe) go to
// fp8_143 with exponent 14, and the exponent field of the result is raised by
// one. Which lanes: a second conversion, of 1.0 (0x38) in those lanes and 0
// elsewhere, puts the flag in the lanes of the result, where 1.0 has the
// exponent's lowest bit set. An integer add keeps -0 and NaN, which a
// multiplication would not (TPC gives -0 * 1 = +0).
#define __TPC_MX_E4M3FN_SPLIT(codes, value, flag)                              \
  const uchar256 __top = (codes & 0x7f) - 0x78; /* 0..6: exponent 15, not NaN */ \
  const minifloat256 value = (minifloat256)v_u8_sel_less_u8_b(__top, 7, codes & 0xf7, codes); \
  const minifloat256 flag = (minifloat256)v_u8_sel_less_u8_b(__top, 7, (uchar256)0x38, (uchar256)0);

#define __TPC_MX_RAISE_F32(v, f) v = as_float64(as_uint64(v) + (as_uint64(f) & 0x00800000))
#define __TPC_MX_RAISE_BF16(v, f) v = as_bfloat128(as_ushort128(v) + (as_ushort128(f) & 0x0080))

__TPC_MX_FN float256 convert_e4m3fn_to_f32(e4m3fn256 codes) {
  const uchar256 bytes = __tpc_mx_order32(as_uchar256(codes));
  __TPC_MX_E4M3FN_SPLIT(bytes, value, flag)
  float256 r = convert_minifloat256_to_float256(value, 0);
  const float256 f = convert_minifloat256_to_float256(flag, 0);
  __TPC_MX_RAISE_F32(r.v1, f.v1);
  __TPC_MX_RAISE_F32(r.v2, f.v2);
  __TPC_MX_RAISE_F32(r.v3, f.v3);
  __TPC_MX_RAISE_F32(r.v4, f.v4);
  return r;
}

__TPC_MX_FN bfloat256 convert_e4m3fn_to_bf16(e4m3fn256 codes) {
  const uchar256 bytes = __tpc_mx_order16(as_uchar256(codes));
  __TPC_MX_E4M3FN_SPLIT(bytes, value, flag)
  bfloat256 r = convert_minifloat256_to_bfloat256(value, 0);
  const bfloat256 f = convert_minifloat256_to_bfloat256(flag, 0);
  __TPC_MX_RAISE_BF16(r.v1, f.v1);
  __TPC_MX_RAISE_BF16(r.v2, f.v2);
  return r;
}
#undef __TPC_MX_RAISE_F32
#undef __TPC_MX_RAISE_BF16
#undef __TPC_MX_E4M3FN_SPLIT

// 2^(c - 127): the code in the exponent field; c = 0 is the subnormal 2^-127.
__TPC_MX_FN float64 __tpc_mx_e8m0fnu_f32(uint64 c) {
  uint64 b = c << 23;
  b = v_u32_sel_eq_u32_b(c, 0, 0x00400000, b);
  b = v_u32_sel_eq_u32_b(c, 255, 0x7fffffff, b);
  return as_float64(b);
}

__TPC_MX_FN bfloat128 __tpc_mx_e8m0fnu_bf16(ushort128 c) {
  ushort128 b = c << 7;
  b = v_u16_sel_eq_u16_b(c, 0, 0x0040, b);
  b = v_u16_sel_eq_u16_b(c, 255, 0x7fff, b);
  return as_bfloat128(b);
}

__TPC_MX_FN float256 convert_e8m0fnu_to_f32(e8m0fnu256 codes) {
  const uint256 w = convert_uchar256_to_uint256(as_uchar256(codes), SW_LINEAR);
  float256 r;
  r.v1 = __tpc_mx_e8m0fnu_f32(w.v1);
  r.v2 = __tpc_mx_e8m0fnu_f32(w.v2);
  r.v3 = __tpc_mx_e8m0fnu_f32(w.v3);
  r.v4 = __tpc_mx_e8m0fnu_f32(w.v4);
  return r;
}

__TPC_MX_FN bfloat256 convert_e8m0fnu_to_bf16(e8m0fnu256 codes) {
  const ushort256 w = convert_uchar256_to_ushort256(as_uchar256(codes), SW_LINEAR);
  bfloat256 r;
  r.v1 = __tpc_mx_e8m0fnu_bf16(w.v1);
  r.v2 = __tpc_mx_e8m0fnu_bf16(w.v2);
  return r;
}

/////////////////////////////////// ENCODING //////////////////////////////////////////////////////

// e2m1fn by counting the rounding boundaries below |x|: a boundary between two
// codes is their midpoint, and a midpoint goes to the code with an even
// mantissa (0.25 -> 0, 0.75 -> 1, 1.25 -> 1, 1.75 -> 2, 2.5 -> 2, 3.5 -> 4,
// 5 -> 4), so it is ">" below a code with an odd mantissa and ">=" below an
// even one. NaN passes no boundary: a zero. The sign is bit 31 (bit 15).
__TPC_MX_FN int64 __tpc_mx_f32_to_e2m1fn(float64 x) {
  const float64 a = v_f32_abs_b(x);
  int64 k = v_i32_sel_grt_f32_b(a, 0.25f, 1, 0);
  k = v_i32_sel_geq_f32_b(a, 0.75f, 2, k);
  k = v_i32_sel_grt_f32_b(a, 1.25f, 3, k);
  k = v_i32_sel_geq_f32_b(a, 1.75f, 4, k);
  k = v_i32_sel_grt_f32_b(a, 2.5f, 5, k);
  k = v_i32_sel_geq_f32_b(a, 3.5f, 6, k);
  k = v_i32_sel_grt_f32_b(a, 5.0f, 7, k);
  return k | (as_int64(as_uint64(x) >> 28) & 8);
}

__TPC_MX_FN short128 __tpc_mx_bf16_to_e2m1fn(bfloat128 x) {
  const bfloat128 a = v_bf16_abs_b(x);
  short128 k = v_i16_sel_grt_bf16_b(a, (bf16)0.25f, 1, 0);
  k = v_i16_sel_geq_bf16_b(a, (bf16)0.75f, 2, k);
  k = v_i16_sel_grt_bf16_b(a, (bf16)1.25f, 3, k);
  k = v_i16_sel_geq_bf16_b(a, (bf16)1.75f, 4, k);
  k = v_i16_sel_grt_bf16_b(a, (bf16)2.5f, 5, k);
  k = v_i16_sel_geq_bf16_b(a, (bf16)3.5f, 6, k);
  k = v_i16_sel_grt_bf16_b(a, (bf16)5.0f, 7, k);
  return k | (as_short128(as_ushort128(x) >> 12) & 8);
}

__TPC_MX_FN e2m1fn256 convert_f32_to_e2m1fn(float256 x) {
  uint256 w;
  w.v1 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v1));
  w.v2 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v2));
  w.v3 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v3));
  w.v4 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v4));
  return as_e2m1fn256(convert_uint256_to_uchar256(w, SW_LINEAR));
}

__TPC_MX_FN e2m1fn256 convert_bf16_to_e2m1fn(bfloat256 x) {
  ushort256 w;
  w.v1 = as_ushort128(__tpc_mx_bf16_to_e2m1fn(x.v1));
  w.v2 = as_ushort128(__tpc_mx_bf16_to_e2m1fn(x.v2));
  return as_e2m1fn256(convert_ushort256_to_uchar256(w, SW_LINEAR));
}

// e4m3fn from two fp8_143 conversions. Below 128 fp8_143 is e4m3fn. From 128
// up, half of x converts with exponent 13 or 14 and adding 8 raises the
// exponent: 240 is 0x77, 256 0x78, 448 0x7e. The halved conversion saturates
// at 0x77 (240, so 480 after the + 8, which e4m3fn lacks): that becomes
// 0x7e (448) instead. NaN converts to 0x7f in the direct conversion.
__TPC_MX_FN uchar256 __tpc_mx_e4m3fn_pick(uchar256 direct, uchar256 halved) {
  const uchar256 m = direct & 0x7f;
  const uchar256 up = v_u8_sel_eq_u8_b(halved & 0x7f, 0x77, halved + 7, halved + 8);
  const uchar256 r = v_u8_sel_geq_u8_b(m, 0x70, up, direct);
  return v_u8_sel_eq_u8_b(m, 0x7f, direct, r);
}

__TPC_MX_FN e4m3fn256 convert_f32_to_e4m3fn(float256 x) {
  float256 h;
  h.v1 = x.v1 * 0.5f;
  h.v2 = x.v2 * 0.5f;
  h.v3 = x.v3 * 0.5f;
  h.v4 = x.v4 * 0.5f;
  const uchar256 direct = (uchar256)convert_float256_to_minifloat256(x, SW_RHNE | SW_LINEAR);
  const uchar256 halved = (uchar256)convert_float256_to_minifloat256(h, SW_RHNE | SW_LINEAR | SW_CLIP_FP);
  return as_e4m3fn256(__tpc_mx_e4m3fn_pick(direct, halved));
}

__TPC_MX_FN e4m3fn256 convert_bf16_to_e4m3fn(bfloat256 x) {
  bfloat256 h;
  h.v1 = x.v1 * (bf16)0.5f;
  h.v2 = x.v2 * (bf16)0.5f;
  const uchar256 direct = (uchar256)convert_bfloat256_to_minifloat256(x, SW_RHNE | SW_LINEAR);
  const uchar256 halved = (uchar256)convert_bfloat256_to_minifloat256(h, SW_RHNE | SW_LINEAR | SW_CLIP_FP);
  return as_e4m3fn256(__tpc_mx_e4m3fn_pick(direct, halved));
}

/////////////////////////////////// PACKED E2M1FN /////////////////////////////////////////////////

// Byte l of pairs, the dual groups of the wanted half of x twice each, takes
// byte l / 2 of that half. Even lanes hold their code in the low nibble, odd
// ones in the high.
__TPC_MX_FN e2m1fn256 __tpc_mx_unpack_e2m1fn(uchar256 pairs) {
  const uchar256 lane = read_lane_id_1b_b();
  const uchar256 r = v_u8_shuffle_b(pairs, ((lane & 63) >> 1) | ((lane >> 1) & 32) | 0x80, 0, pairs, 1, 0);
  return as_e2m1fn256(v_u8_sel_eq_u8_b(lane & 1, 0, r, r >> 4));
}

__TPC_MX_FN e2m1fn256 mx_unpack_low_e2m1fn(e2m1fn512 x) {
  const uchar256 b = as_uchar256(x);
  return __tpc_mx_unpack_e2m1fn(v_u8_mov_dual_group_all_b(b, 0xFFFFFFFF, 0, 0, 1, 1, __TPC_MX_WR_ALL, b, 1, 0));
}

__TPC_MX_FN e2m1fn256 mx_unpack_high_e2m1fn(e2m1fn512 x) {
  const uchar256 b = as_uchar256(x);
  return __tpc_mx_unpack_e2m1fn(v_u8_mov_dual_group_all_b(b, 0xFFFFFFFF, 2, 2, 3, 3, __TPC_MX_WR_ALL, b, 1, 0));
}

// Two codes of a 16-bit lane into its low byte, and those bytes together.
__TPC_MX_FN e2m1fn512 mx_pack_e2m1fn(e2m1fn256 low, e2m1fn256 high) {
  const ushort128 l = as_ushort128(low) & 0x0f0f, h = as_ushort128(high) & 0x0f0f;
  ushort256 w;
  w.v1 = (l | (l >> 4)) & 0xff;
  w.v2 = (h | (h >> 4)) & 0xff;
  return as_e2m1fn512(convert_ushort256_to_uchar256(w, SW_LINEAR));
}

/////////////////////////////////// BLOCK SCALING /////////////////////////////////////////////////

// Maxima of |x| over blocks of 32 lanes, as unsigned integers (|x| bits order
// like the values; NaN is above inf). f32: the block is two dual groups
// (swap them pairwise), then its two groups, then 3 shuffle steps in the
// group of 8. bf16: one dual group: its two groups, then 4 steps in 16.
__TPC_MX_FN float64 mx_absmax32_f32(float64 x) {
  const shuffle_mask_results_t m = gen_shuffle_map_32bit_nolut();
  uint64 a = as_uint64(x) & 0x7fffffff;
  uint64 t = 0;
  t = v_u32_mov_dual_group_all_b(a, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(3, 3, 3, 3), t, 1, 0);
  a = v_u32_max_b(a, t);
  t = v_u32_mov_group_b(a, 0xFFFFFFFF,
                        SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN | SW_DUAL_GROUP1_EN |
                            SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,
                        t, 1, 0);
  a = v_u32_max_b(a, t);
  a = v_u32_max_b(a, v_u32_shuffle_b(a, m.lut1, 0, t, 1, 0));
  a = v_u32_max_b(a, v_u32_shuffle_b(a, m.lut2, 0, t, 1, 0));
  a = v_u32_max_b(a, v_u32_shuffle_b(a, m.lut3, 0, t, 1, 0));
  return as_float64(a);
}

__TPC_MX_FN bfloat128 mx_absmax32_bf16(bfloat128 x) {
  const shuffle_mask_results_t m = gen_shuffle_map_16bit_nolut();
  ushort128 a = as_ushort128(x) & 0x7fff;
  ushort128 t = 0;
  t = v_u16_mov_group_b(a, 0xFFFFFFFF,
                        SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN | SW_DUAL_GROUP1_EN |
                            SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,
                        t, 1, 0);
  a = v_u16_max_b(a, t);
  a = v_u16_max_b(a, v_u16_shuffle_b(a, m.lut1, 0, t, 1, 0));
  a = v_u16_max_b(a, v_u16_shuffle_b(a, m.lut2, 0, t, 1, 0));
  a = v_u16_max_b(a, v_u16_shuffle_b(a, m.lut3, 0, t, 1, 0));
  a = v_u16_max_b(a, v_u16_shuffle_b(a, m.lut4, 0, t, 1, 0));
  return as_bfloat128(a);
}

// The shuffle control by which a 16-bit element takes lane s (0-31) of its
// dual group, in both bytes as Habana's maps have it: the source element in
// its group (bits 0-3), the source group (bit 5) and 0x80 to write. Measured
// on the gaudi2 simulator: each byte of the element takes its own byte of
// the source element; the low byte's bit 7 alone decides the write; and a
// lane takes its source group from the control of lane 16 g + e (g its own
// group, e its source element), not from its own, so lanes left as they are
// must carry the group bit too.
//
// 0x80 is or-ed in after the shift: instcombine makes (v << 8) + v a
// multiplication, whose 16-bit form saturates (TPC lowers it as Habana's
// compiler does), and the or keeps bit 7 known, by which the compiler drops
// the income of a shuffle that writes every lane.
__TPC_MX_FN ushort128 __tpc_mx_control16(ushort128 s) {
  const ushort128 v = (s & 15) | ((s & 16) << 1);
  return ((v << 8) + v) | 0x8080;
}

// Lane i of each dual group takes lane i ^ k.
__TPC_MX_FN uchar256 __tpc_mx_xor_control16(unsigned short k) {
  return as_uchar256(__tpc_mx_control16((read_lane_id_2b_b() & 31) ^ k));
}

#define __TPC_MX_MAX_XOR16(a, k)                                               \
  a = v_u16_max_b(a, v_u16_shuffle_b(a, __tpc_mx_xor_control16(k), 0, a, 1, 0))

// The blocks of four vectors reduced in one: a step on each vector, the two
// pairs merged by lane parity (lane i keeps x_(i & 1) of its pair), a step
// on each pair, merged by bit 1, and the last three steps once.
__TPC_MX_FN bfloat128 mx_absmax32x4_bf16(bfloat128 x0, bfloat128 x1, bfloat128 x2, bfloat128 x3) {
  const ushort128 lane = read_lane_id_2b_b();
  ushort128 a0 = as_ushort128(x0) & 0x7fff;
  ushort128 a1 = as_ushort128(x1) & 0x7fff;
  ushort128 a2 = as_ushort128(x2) & 0x7fff;
  ushort128 a3 = as_ushort128(x3) & 0x7fff;
  __TPC_MX_MAX_XOR16(a0, 1);
  __TPC_MX_MAX_XOR16(a1, 1);
  __TPC_MX_MAX_XOR16(a2, 1);
  __TPC_MX_MAX_XOR16(a3, 1);
  ushort128 a01 = v_u16_sel_eq_u16_b(lane & 1, 0, a0, a1);
  ushort128 a23 = v_u16_sel_eq_u16_b(lane & 1, 0, a2, a3);
  __TPC_MX_MAX_XOR16(a01, 2);
  __TPC_MX_MAX_XOR16(a23, 2);
  ushort128 a = v_u16_sel_eq_u16_b(lane & 2, 0, a01, a23);
  __TPC_MX_MAX_XOR16(a, 4);
  __TPC_MX_MAX_XOR16(a, 8);
  __TPC_MX_MAX_XOR16(a, 16);
  return as_bfloat128(a);
}
// The two blocks of 128 of two vectors (DeepSeek's 1 x 128 activation
// groups) in one: a step on each, merged by lane parity, four more steps in
// the dual group and two dual group swaps.
__TPC_MX_FN bfloat128 mx_absmax128x2_bf16(bfloat128 x0, bfloat128 x1) {
  const ushort128 lane = read_lane_id_2b_b();
  ushort128 a0 = as_ushort128(x0) & 0x7fff;
  ushort128 a1 = as_ushort128(x1) & 0x7fff;
  __TPC_MX_MAX_XOR16(a0, 1);
  __TPC_MX_MAX_XOR16(a1, 1);
  ushort128 a = v_u16_sel_eq_u16_b(lane & 1, 0, a0, a1);
  __TPC_MX_MAX_XOR16(a, 2);
  __TPC_MX_MAX_XOR16(a, 4);
  __TPC_MX_MAX_XOR16(a, 8);
  __TPC_MX_MAX_XOR16(a, 16);
  a = v_u16_max_b(a, v_u16_mov_dual_group_all_b(a, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(3, 3, 3, 3), a, 1, 0));
  a = v_u16_max_b(a, v_u16_mov_dual_group_all_b(a, 0xFFFFFFFF, 2, 3, 0, 1, MkWrA(3, 3, 3, 3), a, 1, 0));
  return as_bfloat128(a);
}
#undef __TPC_MX_MAX_XOR16

// Lane j of each dual group in every lane of it.
__TPC_MX_FN short128 mx_spread_i16(short128 m, int j) {
  return v_i16_shuffle_b(m, (uchar256)(unsigned char)(j | 0x80), 0, m, 1, 0);
}

__TPC_MX_FN bfloat128 mx_spread_bf16(bfloat128 m, int j) {
  return v_bf16_shuffle_b(m, (uchar256)(unsigned char)(j | 0x80), 0, m, 1, 0);
}

// The 16 values of an x4 vector (block d of x(j) in lanes j, j + 4, ... of
// dual group d) into lanes 4 n + j of each dual group of acc, n = 0..7: one
// select. Lane 4 n + j of dual group d then holds block 16 n + 4 j + d.
__TPC_MX_FN short128 mx_collect32x4_i16(short128 acc, short128 m, int n) {
  const short128 group = as_short128((read_lane_id_2b_b() & 31) >> 2);
  return v_i16_sel_eq_i16_b(group, (short)n, m, acc);
}

// Lane L of the result takes lane L / 4 of dual group L % 4 of acc: block
// order. Three dual group rotations, and a shuffle from each into the lanes
// whose source dual group the rotation brought; the other lanes keep their
// value (bit 7 clear) and the group bit. Dual groups 0 and 1 take from group
// 0 of their source, 2 and 3 from group 1.
__TPC_MX_FN short128 mx_order32x4_i16(short128 acc) {
  const ushort128 lane = read_lane_id_2b_b();
  const ushort128 t = lane >> 5;
  const ushort128 c = __tpc_mx_control16(((lane & 31) >> 2) + (t << 3));
  const ushort128 r = ((lane & 3) - t) & 3;
  const ushort128 keep = c & 0x7f7f;
  const short128 c1 = v_i16_mov_dual_group_all_b(acc, 0xFFFFFFFF, 1, 2, 3, 0, MkWrA(3, 3, 3, 3), acc, 1, 0);
  const short128 c2 = v_i16_mov_dual_group_all_b(acc, 0xFFFFFFFF, 2, 3, 0, 1, MkWrA(3, 3, 3, 3), acc, 1, 0);
  const short128 c3 = v_i16_mov_dual_group_all_b(acc, 0xFFFFFFFF, 3, 0, 1, 2, MkWrA(3, 3, 3, 3), acc, 1, 0);
  short128 o = 0;
  o = v_i16_shuffle_b(acc, as_uchar256(v_u16_sel_eq_u16_b(r, 0, c, keep)), 0, o, 1, 0);
  o = v_i16_shuffle_b(c1, as_uchar256(v_u16_sel_eq_u16_b(r, 1, c, keep)), 0, o, 1, 0);
  o = v_i16_shuffle_b(c2, as_uchar256(v_u16_sel_eq_u16_b(r, 2, c, keep)), 0, o, 1, 0);
  return v_i16_shuffle_b(c3, as_uchar256(v_u16_sel_eq_u16_b(r, 3, c, keep)), 0, o, 1, 0);
}

// The ceiling rule on the bits: amax = m_a 2^e_a and max = m_M 2^e_M with
// m in [1, 2); the smallest k with max 2^k >= amax is e_a - e_M, plus one
// when m_a > m_M.
__TPC_MX_FN int64 mx_scale_ceil_f32(float64 amax, float max) {
  const int mb = as_int(max);
  const int64 b = as_int64(amax);
  int64 code = (b >> 23) - ((mb >> 23) - 127);
  code = v_i32_add_vb(code, 1, 0, code, v_i32_cmp_grt_b(b & 0x7fffff, mb & 0x7fffff), 0);
  code = v_i32_min_b(v_i32_max_b(code, 0), 254);
  return v_i32_sel_geq_i32_b(b, 0x7f800000, 255, code);
}

__TPC_MX_FN int64 mx_scale_floor_f32(float64 amax, int emax) {
  const int64 b = as_int64(amax);
  int64 code = v_i32_min_b(v_i32_max_b((b >> 23) - emax, 0), 254);
  return v_i32_sel_geq_i32_b(b, 0x7f800000, 255, code);
}

__TPC_MX_FN short128 mx_scale_ceil_bf16(bfloat128 amax, float max) {
  const int mb = as_int(max);
  const short128 b = as_short128(amax);
  short128 code = (b >> 7) - (short)((mb >> 23) - 127);
  code = v_i16_add_vb(code, 1, 0, code, v_i16_cmp_grt_b(b & 0x7f, (short)((mb >> 16) & 0x7f)), 0);
  code = v_i16_min_b(v_i16_max_b(code, 0), 254);
  return v_i16_sel_geq_i16_b(b, 0x7f80, 255, code);
}

__TPC_MX_FN short128 mx_scale_floor_bf16(bfloat128 amax, int emax) {
  const short128 b = as_short128(amax);
  short128 code = v_i16_min_b(v_i16_max_b((b >> 7) - (short)emax, 0), 254);
  return v_i16_sel_geq_i16_b(b, 0x7f80, 255, code);
}

__TPC_MX_FN float64 mx_scale_reciprocal_f32(int64 code) {
  return __tpc_mx_e8m0fnu_f32(as_uint64(v_i32_sel_eq_i32_b(code, 255, 255, 254 - code)));
}

__TPC_MX_FN bfloat128 mx_scale_reciprocal_bf16(short128 code) {
  return __tpc_mx_e8m0fnu_bf16(as_ushort128(v_i16_sel_eq_i16_b(code, 255, 255, (short128)254 - code)));
}

// Copy dual group 0 (lanes 0-63) to all four, then shuffle lane i from lane
// first + i / 32 of its dual group.
__TPC_MX_FN e8m0fnu256 mx_expand_scales32(e8m0fnu256 scales, int first) {
  const uchar256 s = as_uchar256(scales);
  const uchar256 all = v_u8_mov_dual_group_all_b(s, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), s, 1, 0);
  return as_e8m0fnu256(
      v_u8_shuffle_b(all, ((read_lane_id_1b_b() >> 5) + (unsigned char)first) | 0x80, 0, (uchar256)0));
}

// Lanes first..first + 15 of scales (first a multiple of 16, so that they are
// in one group) to the low bytes of elements 0-15 of dual group 0, 1 << shift
// bytes wide; the other lanes keep that group in their controls. The 16 codes
// of a 16-aligned block are gathered, not 8: the two halves' expansions then
// share this, the decoding and the broadcast (gemv_mxfp4_f32 takes (s, 0) and
// (s, 8) in each step).
__TPC_MX_FN uchar256 __tpc_mx_gather16(uchar256 scales, int first, int shift) {
  const uchar256 p = read_lane_id_1b_b();
  const uchar256 at = v_u8_sel_less_u8_b(p, (unsigned char)(16 << shift), (uchar256)0, (uchar256)1);
  const uchar256 pick = v_u8_sel_eq_u8_b(at | (p & (unsigned char)((1 << shift) - 1)), 0,
                                         (p >> shift) | 0x80, (uchar256)0);
  return v_u8_shuffle_b(scales, pick + (unsigned char)first, 0, (uchar256)0, 1, 0);
}

// f32: lane l of vector q is element 64 q + l, of block 2 q + l / 32; the
// lanes of dual group d hold block 2 q + d / 2. Codes first & ~15 .. + 7 are
// in group 0 of each dual group, the next 8 in group 1 (bit 5 of a 32-bit
// shuffle's control picks the source group, bits 0-2 the element).
__TPC_MX_FN float256 mx_expand_scales32_f32(e8m0fnu256 scales, int first) {
  const float64 s = __tpc_mx_e8m0fnu_f32(as_uint64(__tpc_mx_gather16(as_uchar256(scales), first & ~15, 2)));
  const float64 all = v_f32_mov_dual_group_all_b(s, 0xFFFFFFFF, 0, 0, 0, 0, __TPC_MX_WR_ALL, s, 1, 0);
  const uchar256 d2 = (read_lane_id_1b_b() >> 7) | (unsigned char)(0x80 | ((first & 8) << 2));
  float256 r;
  r.v1 = v_f32_shuffle_b(all, d2, 0, all, 1, 0);
  r.v2 = v_f32_shuffle_b(all, d2 + 2, 0, all, 1, 0);
  r.v3 = v_f32_shuffle_b(all, d2 + 4, 0, all, 1, 0);
  r.v4 = v_f32_shuffle_b(all, d2 + 6, 0, all, 1, 0);
  return r;
}

// bf16: lane l of vector q is element 128 q + l, of block 4 q + l / 32, the
// dual group of the lane. The 16 codes are elements 0-15 of group 0.
__TPC_MX_FN bfloat256 mx_expand_scales32_bf16(e8m0fnu256 scales, int first) {
  const bfloat128 s = __tpc_mx_e8m0fnu_bf16(as_ushort128(__tpc_mx_gather16(as_uchar256(scales), first & ~15, 1)));
  const bfloat128 all = v_bf16_mov_dual_group_all_b(s, 0xFFFFFFFF, 0, 0, 0, 0, __TPC_MX_WR_ALL, s, 1, 0);
  const uchar256 d = (read_lane_id_1b_b() >> 6) | (unsigned char)(0x80 | (first & 8));
  bfloat256 r;
  r.v1 = v_bf16_shuffle_b(all, d, 0, all, 1, 0);
  r.v2 = v_bf16_shuffle_b(all, d + 4, 0, all, 1, 0);
  return r;
}
#undef __TPC_MX_WR_ALL
