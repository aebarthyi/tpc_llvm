// Inputs for the reduce kernels: make_<T>(bits, ..., kind, k) turns a
// row of random bits (and, for floats, uniform values in [-10, 10]) into a
// vector of one kind of values with special lane(s) k, and TEST_MAPS_<N>
// fills the maps of a _noshuffle form: mode 0 the LUT maps of the base
// reductions, mode 1 maps of the exact partner i ^ 2^n, mode 2 random bytes
// (rows r .. r + 4 of `bytes`, which has ROWS rows).

#ifndef REDUCE_TEST_H
#define REDUCE_TEST_H

// A vector of kind `kind` from random bits b and uniform values u in
// [-10, 10]; k and k2 = (k + 32) % 64 are its special lanes.
static inline float64 make_f32(uint64 b, float64 u, int kind, int k) {
  const uint64 lane = read_lane_id_4b_b();
  const unsigned k2 = (k + 32) & 63;
  uint64 x = as_uint64(u);
  if (kind == 1)        // 2^-30 .. 2^33, either sign
    x = (b & 0x9FFFFFFFU) + 0x30800000U;
  else if (kind == 2) { // +1e30 and -1e30 among small values
    x = v_u32_sel_eq_u32_b(lane, k, 0x7149F2CAU, x);
    x = v_u32_sel_eq_u32_b(lane, k2, 0xF149F2CAU, x);
  } else if (kind == 3) // +-1e8 and +-1
    x = v_u32_sel_eq_u32_b(b & 1U, 0U, 0x3F800000U, 0x4CBEBC20U) | (b & 0x80000000U);
  else if (kind == 4)   // a NaN
    x = v_u32_sel_eq_u32_b(lane, k, b | 0x7F800001U, x);
  else if (kind == 5)   // +inf
    x = v_u32_sel_eq_u32_b(lane, k, 0x7F800000U, x);
  else if (kind == 6) { // +inf and -inf
    x = v_u32_sel_eq_u32_b(lane, k, 0x7F800000U, x);
    x = v_u32_sel_eq_u32_b(lane, k2, 0xFF800000U, x);
  } else if (kind == 7) // denormals
    x = b & 0x807FFFFFU;
  else if (kind == 8)   // denormals and the smallest normals
    x = (b & 0x807FFFFFU) | ((lane & 1U) << 23);
  else if (kind == 9)   // +0 and -0
    x = b & 0x80000000U;
  else if (kind == 10)  // -0 but +0 at k
    x = v_u32_sel_eq_u32_b(lane, k, 0U, (uint64)0x80000000U);
  else if (kind == 11)  // any bits
    x = b;
  else if (kind == 12)  // 2^127 .. 2^128, either sign: overflows
    x = (b & 0x807FFFFFU) | 0x7F000000U;
  else if (kind == 13) { // two NaNs of other payloads
    x = v_u32_sel_eq_u32_b(lane, k, b | 0x7FC00000U, x);
    x = v_u32_sel_eq_u32_b(lane, k2, (b >> 9) | 0xFF800001U, x);
  } else if (kind == 14) // 0.984 .. 1.016, for products
    x = 0x3F7C0000U + (b & 0x7FFFFU);
  else if (kind == 15) { // 2^-126 .. 2^-122, either sign, a denormal at k
    x = (b & 0x81FFFFFFU) + 0x00800000U;
    x = v_u32_sel_eq_u32_b(lane, k, b & 0x807FFFFFU, x);
  }
  return as_float64(x);
}

// A vector of kind `kind` from random bits b and uniform values u in
// [-10, 10]; k and k2 = (k + 64) % 128 are its special lanes.
static inline bfloat128 make_bf16(ushort128 b, bfloat128 u, int kind, int k) {
  const ushort128 lane = read_lane_id_2b_b();
  const unsigned short k2 = (k + 64) & 127;
  ushort128 x = as_ushort128(u);
  if (kind == 1)        // 2^-30 .. 2^33, either sign
    x = (b & 0x9FFF) + 0x3080;
  else if (kind == 2) { // +1e30 and -1e30 among small values
    x = v_u16_sel_eq_u16_b(lane, k, 0x7149, x);
    x = v_u16_sel_eq_u16_b(lane, k2, 0xF149, x);
  } else if (kind == 3) // +-1e8 and +-1
    x = v_u16_sel_eq_u16_b(b & 1, 0, 0x3F80, 0x4CBF) | (b & 0x8000);
  else if (kind == 4)   // a NaN
    x = v_u16_sel_eq_u16_b(lane, k, b | 0x7F81, x);
  else if (kind == 5)   // +inf
    x = v_u16_sel_eq_u16_b(lane, k, 0x7F80, x);
  else if (kind == 6) { // +inf and -inf
    x = v_u16_sel_eq_u16_b(lane, k, 0x7F80, x);
    x = v_u16_sel_eq_u16_b(lane, k2, 0xFF80, x);
  } else if (kind == 7) // denormals
    x = b & 0x807F;
  else if (kind == 8)   // denormals and the smallest normals
    x = (b & 0x807F) | ((lane & 1) << 7);
  else if (kind == 9)   // +0 and -0
    x = b & 0x8000;
  else if (kind == 10)  // -0 but +0 at k
    x = v_u16_sel_eq_u16_b(lane, k, 0, (ushort128)0x8000);
  else if (kind == 11)  // any bits
    x = b;
  else if (kind == 12)  // 2^127 .. 2^128, either sign: overflows
    x = (b & 0x807F) | 0x7F00;
  else if (kind == 13) { // two NaNs of other payloads
    x = v_u16_sel_eq_u16_b(lane, k, b | 0x7FC0, x);
    x = v_u16_sel_eq_u16_b(lane, k2, (b >> 9) | 0xFF81, x);
  } else if (kind == 14) // 1.0 and 256 at k: 383 needs 9 bits
    x = v_u16_sel_eq_u16_b(lane, k, 0x4380, (ushort128)0x3F80);
  else if (kind == 15) { // 2^-126 .. 2^-122, either sign, a denormal at k
    x = (b & 0x81FF) + 0x0080;
    x = v_u16_sel_eq_u16_b(lane, k, b & 0x807F, x);
  }
  return as_bfloat128(x);
}

// A vector of kind `kind` from random bits b and uniform values u in
// [-10, 10]; k and k2 = (k + 64) % 128 are its special lanes.
static inline half128 make_f16(ushort128 b, half128 u, int kind, int k) {
  const ushort128 lane = read_lane_id_2b_b();
  const unsigned short k2 = (k + 64) & 127;
  ushort128 x = as_ushort128(u);
  if (kind == 1)        // 2^-11 .. 2^5, either sign
    x = (b & 0xBFFF) + 0x1000;
  else if (kind == 2) { // +60000 and -60000 among small values
    x = v_u16_sel_eq_u16_b(lane, k, 0x7B53, x);
    x = v_u16_sel_eq_u16_b(lane, k2, 0xFB53, x);
  } else if (kind == 3) // +-1000 and +-1
    x = v_u16_sel_eq_u16_b(b & 1, 0, 0x3C00, 0x63D0) | (b & 0x8000);
  else if (kind == 4)   // a NaN
    x = v_u16_sel_eq_u16_b(lane, k, b | 0x7C01, x);
  else if (kind == 5)   // +inf
    x = v_u16_sel_eq_u16_b(lane, k, 0x7C00, x);
  else if (kind == 6) { // +inf and -inf
    x = v_u16_sel_eq_u16_b(lane, k, 0x7C00, x);
    x = v_u16_sel_eq_u16_b(lane, k2, 0xFC00, x);
  } else if (kind == 7) // denormals
    x = b & 0x83FF;
  else if (kind == 8)   // denormals and the smallest normals
    x = (b & 0x83FF) | ((lane & 1) << 10);
  else if (kind == 9)   // +0 and -0
    x = b & 0x8000;
  else if (kind == 10)  // -0 but +0 at k
    x = v_u16_sel_eq_u16_b(lane, k, 0, (ushort128)0x8000);
  else if (kind == 11)  // any bits
    x = b;
  else if (kind == 12)  // 2^15 .. 2^16, either sign: overflows
    x = (b & 0x83FF) | 0x7800;
  else if (kind == 13) { // two NaNs of other payloads
    x = v_u16_sel_eq_u16_b(lane, k, b | 0x7E00, x);
    x = v_u16_sel_eq_u16_b(lane, k2, (b >> 7) | 0xFC01, x);
  } else if (kind == 14) // 1.0 and 2048 at k: 2175 needs 12 bits
    x = v_u16_sel_eq_u16_b(lane, k, 0x6800, (ushort128)0x3C00);
  else if (kind == 15) { // 2^-14 .. 2^-12, either sign, a denormal at k
    x = (b & 0x87FF) + 0x0400;
    x = v_u16_sel_eq_u16_b(lane, k, b & 0x83FF, x);
  }
  return as_half128(x);
}

// A vector of kind `kind` from random bits b; k is its special lane.
static inline uint64 make_32(uint64 b, int kind, int k) {
  const uint64 lane = read_lane_id_4b_b();
  uint64 x = b;
  if (kind == 1)        // -128 .. 127
    x = (b & 0xFFU) + 0xFFFFFF80U;
  else if (kind == 2)   // INT_MAX among positive values
    x = v_u32_sel_eq_u32_b(lane, k, 0x7FFFFFFFU, b & 0x7FFFFFFFU);
  else if (kind == 3)   // INT_MIN among negative values
    x = v_u32_sel_eq_u32_b(lane, k, 0x80000000U, b | 0x80000000U);
  else if (kind == 4)   // all INT_MAX
    x = 0x7FFFFFFFU;
  else if (kind == 5)   // all INT_MIN
    x = 0x80000000U;
  else if (kind == 6)   // INT_MAX and INT_MIN
    x = v_u32_sel_eq_u32_b(b & 1U, 0U, 0x7FFFFFFFU, 0x80000000U);
  else if (kind == 7)   // 0 but -1 at k
    x = v_u32_sel_eq_u32_b(lane, k, 0xFFFFFFFFU, 0U);
  else if (kind == 8)   // 0 .. 2^26: the sum is near 2^32
    x = b >> 6;
  else if (kind == 9)   // +-2^30
    x = v_u32_sel_eq_u32_b(b & 1U, 0U, 0x40000000U, 0xC0000000U);
  else if (kind == 10)  // 0 .. INT_MAX
    x = b & 0x7FFFFFFFU;
  else if (kind == 11)  // all -1
    x = 0xFFFFFFFFU;
  else if (kind == 12)  // the lane id
    x = lane;
  else if (kind == 13)  // INT_MAX and -1 in turn
    x = v_u32_sel_eq_u32_b(lane & 1U, 0U, 0x7FFFFFFFU, 0xFFFFFFFFU);
  else if (kind == 14)  // INT_MIN at k
    x = v_u32_sel_eq_u32_b(lane, k, 0x80000000U, b);
  else if (kind == 15)  // INT_MAX at k
    x = v_u32_sel_eq_u32_b(lane, k, 0x7FFFFFFFU, b);
  return x;
}

// A vector of kind `kind` from random bits b; k is its special lane.
static inline ushort128 make_16(ushort128 b, int kind, int k) {
  const ushort128 lane = read_lane_id_2b_b();
  ushort128 x = b;
  if (kind == 1)        // -128 .. 127
    x = (b & 0xFF) + 0xFF80;
  else if (kind == 2)   // SHRT_MAX among positive values
    x = v_u16_sel_eq_u16_b(lane, k, 0x7FFF, b & 0x7FFF);
  else if (kind == 3)   // SHRT_MIN among negative values
    x = v_u16_sel_eq_u16_b(lane, k, 0x8000, b | 0x8000);
  else if (kind == 4)   // all SHRT_MAX
    x = 0x7FFF;
  else if (kind == 5)   // all SHRT_MIN
    x = 0x8000;
  else if (kind == 6)   // SHRT_MAX and SHRT_MIN
    x = v_u16_sel_eq_u16_b(b & 1, 0, 0x7FFF, 0x8000);
  else if (kind == 7)   // 0 but -1 at k
    x = v_u16_sel_eq_u16_b(lane, k, 0xFFFF, 0);
  else if (kind == 8)   // 0 .. 2^9: the sum is near 2^16
    x = b >> 7;
  else if (kind == 9)   // +-2^14
    x = v_u16_sel_eq_u16_b(b & 1, 0, 0x4000, 0xC000);
  else if (kind == 10)  // 0 .. SHRT_MAX
    x = b & 0x7FFF;
  else if (kind == 11)  // all -1
    x = 0xFFFF;
  else if (kind == 12)  // the lane id
    x = lane;
  else if (kind == 13)  // SHRT_MAX and -1 in turn
    x = v_u16_sel_eq_u16_b(lane & 1, 0, 0x7FFF, 0xFFFF);
  else if (kind == 14)  // SHRT_MIN at k
    x = v_u16_sel_eq_u16_b(lane, k, 0x8000, b);
  else if (kind == 15)  // SHRT_MAX at k
    x = v_u16_sel_eq_u16_b(lane, k, 0x7FFF, b);
  return x;
}

// A vector of kind `kind` from random bytes b; k is its special lane.
static inline uchar256 make_8(uchar256 b, int kind, int k) {
  const uchar256 lane = read_lane_id_1b_b();
  uchar256 x = b;
  if (kind == 1)        // 0x80 among 0x00 .. 0x7f
    x = v_u8_sel_eq_u8_b(lane, k, 0x80, b & 0x7F);
  else if (kind == 2)   // 0x7f among 0x80 .. 0xff
    x = v_u8_sel_eq_u8_b(lane, k, 0x7F, b | 0x80);
  else if (kind == 3)   // 0 among odd values
    x = v_u8_sel_eq_u8_b(lane, k, 0, b | 1);
  else if (kind == 4)   // 0xff among even values
    x = v_u8_sel_eq_u8_b(lane, k, 0xFF, b & 0xFE);
  else if (kind == 5)   // all lanes k
    x = (unsigned char)k;
  else if (kind == 6)   // k ^ 0x5a among 0x50 .. 0x5f
    x = v_u8_sel_eq_u8_b(lane, k, (unsigned char)(k ^ 0x5A), (b & 0x0F) | 0x50);
  else if (kind == 7)   // the lane id
    x = lane;
  return x;
}

// A vector of kind `kind` from random bytes b; k is its special lane.
static inline uchar256 make_fp8(uchar256 b, int kind, int k) {
  const uchar256 lane = read_lane_id_1b_b();
  uchar256 x = b;
  if (kind == 1)        // +0 and -0
    x = b & 0x80;
  else if (kind == 2)   // byte k among positive values
    x = v_u8_sel_eq_u8_b(lane, k, (unsigned char)k, b & 0x7F);
  else if (kind == 3)   // byte k among negative values
    x = v_u8_sel_eq_u8_b(lane, k, (unsigned char)k, b | 0x80);
  else if (kind == 4)   // -0 among +0
    x = v_u8_sel_eq_u8_b(lane, k, 0x80, 0);
  else if (kind == 5)   // +0 among -0
    x = v_u8_sel_eq_u8_b(lane, k, 0, (uchar256)0x80);
  else if (kind == 6) { // 0x7f and 0xff
    x = v_u8_sel_eq_u8_b(lane, k, 0x7F, b);
    x = v_u8_sel_eq_u8_b(lane, (unsigned char)(k + 128), 0xFF, x);
  } else if (kind == 7) // byte k ^ 0x80 among values close together
    x = v_u8_sel_eq_u8_b(lane, k, (unsigned char)(k ^ 0x80), (b & 0x0F) | 0x30);
  return x;
}

#define TEST_RANDOM_MAPS(M, R, ROWS, BYTES)                                    \
  {                                                                            \
    int5 c_ = 0;                                                               \
    c_[1] = (R);                                                               \
    M.lut1 = v_u8_ld_tnsr_b(c_, BYTES);                                        \
    c_[1] = ((R) + 1) & ((ROWS) - 1);                                          \
    M.lut2 = v_u8_ld_tnsr_b(c_, BYTES);                                        \
    c_[1] = ((R) + 2) & ((ROWS) - 1);                                          \
    M.lut3 = v_u8_ld_tnsr_b(c_, BYTES);                                        \
    c_[1] = ((R) + 3) & ((ROWS) - 1);                                          \
    M.lut4 = v_u8_ld_tnsr_b(c_, BYTES);                                        \
    c_[1] = ((R) + 4) & ((ROWS) - 1);                                          \
    M.lut5 = v_u8_ld_tnsr_b(c_, BYTES);                                        \
  }

// 32-bit maps: 8 elements a group; the control byte in all 4 bytes.
#define TEST_MAPS_32(M, MODE, R, ROWS, BYTES)                                  \
  {                                                                            \
    const uint64 lane_ = read_lane_id_4b_b();                                  \
    const uint64 e_ = lane_ & 7U, g_ = ((lane_ & 8U) << 2) | 0x80U;            \
    TEST_RANDOM_MAPS(M, R, ROWS, BYTES)                                        \
    if ((MODE) == 0) {                                                         \
      const float128 c12_ = v_f32_lookup_2c(lane_, 287, 0, (float128){0}, 1, 0); \
      M.lut1 = as_uchar256(v_f32_lookup_1c(lane_, 287, 0, (float64)0, 1, 0)); \
      M.lut2 = as_uchar256(c12_.v1);                                           \
      M.lut3 = as_uchar256(c12_.v2);                                           \
    } else if ((MODE) == 1) {                                                  \
      M.lut1 = as_uchar256(((e_ ^ 1U) | g_) * 0x01010101U);                    \
      M.lut2 = as_uchar256(((e_ ^ 2U) | g_) * 0x01010101U);                    \
      M.lut3 = as_uchar256(((e_ ^ 4U) | g_) * 0x01010101U);                    \
    }                                                                          \
  }

// 16-bit maps: 16 elements a group; the control byte in both bytes. The
// copy into the upper byte uses v_u16_shl_b: written as << 8 | x, both
// compilers turn it into a 16-bit multiply they get wrong (see REPORT.md).
#define TEST_MAPS_16(M, MODE, R, ROWS, BYTES)                                  \
  {                                                                            \
    const uint64 lane_ = read_lane_id_4b_b();                                  \
    const ushort128 el_ = read_lane_id_2b_b();                                 \
    const ushort128 e_ = el_ & 15, g_ = ((el_ & 16) << 1) | 0x80;              \
    TEST_RANDOM_MAPS(M, R, ROWS, BYTES)                                        \
    if ((MODE) == 0) {                                                         \
      const float128 c01_ = v_f32_lookup_2c(lane_, 140, 0, (float128){0}, 1, 0); \
      const float128 c23_ = v_f32_lookup_2c(lane_ + 64, 140, 0, (float128){0}, 1, 0); \
      M.lut1 = as_uchar256(c01_.v1);                                           \
      M.lut2 = as_uchar256(c01_.v2);                                           \
      M.lut3 = as_uchar256(c23_.v1);                                           \
      M.lut4 = as_uchar256(c23_.v2);                                           \
    } else if ((MODE) == 1) {                                                  \
      const ushort128 l1_ = (e_ ^ 1) | g_, l2_ = (e_ ^ 2) | g_;                \
      const ushort128 l3_ = (e_ ^ 4) | g_, l4_ = (e_ ^ 8) | g_;                \
      M.lut1 = as_uchar256(v_u16_shl_b(l1_, 8) | l1_);                         \
      M.lut2 = as_uchar256(v_u16_shl_b(l2_, 8) | l2_);                         \
      M.lut3 = as_uchar256(v_u16_shl_b(l3_, 8) | l3_);                         \
      M.lut4 = as_uchar256(v_u16_shl_b(l4_, 8) | l4_);                         \
    }                                                                          \
  }

// 8-bit maps: 32 elements a group.
#define TEST_MAPS_8(M, MODE, R, ROWS, BYTES)                                   \
  {                                                                            \
    const uint64 lane_ = read_lane_id_4b_b();                                  \
    const uchar256 el_ = read_lane_id_1b_b();                                  \
    const uchar256 e_ = el_ & 31, g_ = (el_ & 32) | 0x80;                      \
    TEST_RANDOM_MAPS(M, R, ROWS, BYTES)                                        \
    if ((MODE) == 0) {                                                         \
      const float128 c12_ = v_f32_lookup_2c(lane_, 141, 0, (float128){0}, 1, 0); \
      const float128 c34_ = v_f32_lookup_2c(lane_ + 64, 141, 0, (float128){0}, 1, 0); \
      M.lut1 = as_uchar256(v_f32_lookup_1c(lane_, 141, 0, (float64)0, 1, 0)); \
      M.lut2 = as_uchar256(c12_.v1);                                           \
      M.lut3 = as_uchar256(c12_.v2);                                           \
      M.lut4 = as_uchar256(c34_.v1);                                           \
      M.lut5 = as_uchar256(c34_.v2);                                           \
    } else if ((MODE) == 1) {                                                  \
      M.lut1 = (e_ ^ 1) | g_;                                                  \
      M.lut2 = (e_ ^ 2) | g_;                                                  \
      M.lut3 = (e_ ^ 4) | g_;                                                  \
      M.lut4 = (e_ ^ 8) | g_;                                                  \
      M.lut5 = (e_ ^ 16) | g_;                                                 \
    }                                                                          \
  }

#endif // REDUCE_TEST_H
