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

__TPC_MX_FN float256 convert_e2m1fn_to_f32(uchar256 codes) {
  return convert_minifloat256_to_float256(__tpc_mx_e2m1fn_to_fp8(codes), SW_LINEAR);
}

__TPC_MX_FN bfloat256 convert_e2m1fn_to_bf16(uchar256 codes) {
  return convert_minifloat256_to_bfloat256(__tpc_mx_e2m1fn_to_fp8(codes), SW_LINEAR);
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

__TPC_MX_FN float256 convert_e4m3fn_to_f32(uchar256 codes) {
  __TPC_MX_E4M3FN_SPLIT(codes, value, flag)
  float256 r = convert_minifloat256_to_float256(value, SW_LINEAR);
  const float256 f = convert_minifloat256_to_float256(flag, SW_LINEAR);
  __TPC_MX_RAISE_F32(r.v1, f.v1);
  __TPC_MX_RAISE_F32(r.v2, f.v2);
  __TPC_MX_RAISE_F32(r.v3, f.v3);
  __TPC_MX_RAISE_F32(r.v4, f.v4);
  return r;
}

__TPC_MX_FN bfloat256 convert_e4m3fn_to_bf16(uchar256 codes) {
  __TPC_MX_E4M3FN_SPLIT(codes, value, flag)
  bfloat256 r = convert_minifloat256_to_bfloat256(value, SW_LINEAR);
  const bfloat256 f = convert_minifloat256_to_bfloat256(flag, SW_LINEAR);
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

__TPC_MX_FN float256 convert_e8m0fnu_to_f32(uchar256 codes) {
  const uint256 w = convert_uchar256_to_uint256(codes, SW_LINEAR);
  float256 r;
  r.v1 = __tpc_mx_e8m0fnu_f32(w.v1);
  r.v2 = __tpc_mx_e8m0fnu_f32(w.v2);
  r.v3 = __tpc_mx_e8m0fnu_f32(w.v3);
  r.v4 = __tpc_mx_e8m0fnu_f32(w.v4);
  return r;
}

__TPC_MX_FN bfloat256 convert_e8m0fnu_to_bf16(uchar256 codes) {
  const ushort256 w = convert_uchar256_to_ushort256(codes, SW_LINEAR);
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

__TPC_MX_FN uchar256 convert_f32_to_e2m1fn(float256 x) {
  uint256 w;
  w.v1 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v1));
  w.v2 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v2));
  w.v3 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v3));
  w.v4 = as_uint64(__tpc_mx_f32_to_e2m1fn(x.v4));
  return convert_uint256_to_uchar256(w, SW_LINEAR);
}

__TPC_MX_FN uchar256 convert_bf16_to_e2m1fn(bfloat256 x) {
  ushort256 w;
  w.v1 = as_ushort128(__tpc_mx_bf16_to_e2m1fn(x.v1));
  w.v2 = as_ushort128(__tpc_mx_bf16_to_e2m1fn(x.v2));
  return convert_ushort256_to_uchar256(w, SW_LINEAR);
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

__TPC_MX_FN uchar256 convert_f32_to_e4m3fn(float256 x) {
  float256 h;
  h.v1 = x.v1 * 0.5f;
  h.v2 = x.v2 * 0.5f;
  h.v3 = x.v3 * 0.5f;
  h.v4 = x.v4 * 0.5f;
  const uchar256 direct = (uchar256)convert_float256_to_minifloat256(x, SW_RHNE | SW_LINEAR);
  const uchar256 halved = (uchar256)convert_float256_to_minifloat256(h, SW_RHNE | SW_LINEAR | SW_CLIP_FP);
  return __tpc_mx_e4m3fn_pick(direct, halved);
}

__TPC_MX_FN uchar256 convert_bf16_to_e4m3fn(bfloat256 x) {
  bfloat256 h;
  h.v1 = x.v1 * (bf16)0.5f;
  h.v2 = x.v2 * (bf16)0.5f;
  const uchar256 direct = (uchar256)convert_bfloat256_to_minifloat256(x, SW_RHNE | SW_LINEAR);
  const uchar256 halved = (uchar256)convert_bfloat256_to_minifloat256(h, SW_RHNE | SW_LINEAR | SW_CLIP_FP);
  return __tpc_mx_e4m3fn_pick(direct, halved);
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
__TPC_MX_FN uchar256 mx_expand_scales32(uchar256 scales, int first) {
  const uchar256 all = v_u8_mov_dual_group_all_b(scales, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), scales, 1, 0);
  return v_u8_shuffle_b(all, ((read_lane_id_1b_b() >> 5) + (unsigned char)first) | 0x80, 0, (uchar256)0);
}
