// Test inputs for the mathrest kernels (included by both compilers).
//
// f32: a tensor of 1024 x F32_ROWS elements, 16 vectors of 64 per row.
//   rows   0..255  exponent field r, random sign and mantissa (r = 0:
//                  denormals, r = 255: inf and NaN)
//   rows 256..259  every exponent (lane + 64 * (v & 3)), sign (v >> 2) & 1,
//                  mantissa 0, 1, 0x7fffff, 0x400000 (so +-0, +-inf, the
//                  smallest/largest denormals, quiet and signalling NaNs),
//                  plus random low bits when v >= 8
//   row  260       the 64 values of special_f32 (lane), sign v & 1
//   rows 261..292  the dense sweep (i - 16384) / 1024, i = 0..32767
//   rows 293..300  the random input times 2^(4k - 16), k = 0..7
//   rows 301..304  the random input times 2^(4k + 16), k = 0..3 (huge)
// 16-bit: every bit pattern, row r lane l = r * 128 + l, 512 rows.

#define F32_ROWS 305
#define F32_SPECIAL_ROW 260

// 64 interesting f32 bit patterns (positive; the callers add the sign).
static inline unsigned special_f32(int k) {
  switch (k) {
  case 0: return 0;                   // 0
  case 1: return 1;                   // smallest denormal
  case 2: return 0x3ff;
  case 3: return 0x400000;
  case 4: return 0x7fffff;            // largest denormal
  case 5: return 0x800000;            // FLT_MIN
  case 6: return 0x800001;
  case 7: return 0x1000000;
  case 8: return 0x33800000;          // 2^-24
  case 9: return 0x38000000;          // 2^-15
  case 10: return 0x3effffff;
  case 11: return 0x3f000000;         // 0.5
  case 12: return 0x3f000001;
  case 13: return 0x3f3504f3;         // sqrt(0.5)
  case 14: return 0x3f490fdb;         // pi / 4
  case 15: return 0x3f7fffff;
  case 16: return 0x3f800000;         // 1
  case 17: return 0x3f800001;
  case 18: return 0x3fc00000;         // 1.5
  case 19: return 0x3fc90fdb;         // pi / 2
  case 20: return 0x3fffffff;
  case 21: return 0x40000000;         // 2
  case 22: return 0x40400000;         // 3
  case 23: return 0x40490fdb;         // pi
  case 24: return 0x40800000;         // 4
  case 25: return 0x40c90fdb;         // 2 pi
  case 26: return 0x40e00000;         // 7
  case 27: return 0x41000000;         // 8
  case 28: return 0x41100000;         // 9
  case 29: return 0x41200000;         // 10
  case 30: return 0x41300000;         // 11
  case 31: return 0x41c80000;         // 25
  case 32: return 0x42c80000;         // 100
  case 33: return 0x42b17218;         // 88.72
  case 34: return 0x447a0000;         // 1000
  case 35: return 0x45fff800;         // 8191
  case 36: return 0x46000000;         // 8192
  case 37: return 0x46400000;         // 12288
  case 38: return 0x473fff00;
  case 39: return 0x47400000;         // 49152
  case 40: return 0x48400000;         // 196608
  case 41: return 0x48400001;
  case 42: return 0x4b000000;         // 2^23
  case 43: return 0x4b7fffff;         // 2^24 - 1
  case 44: return 0x4b800000;         // 2^24
  case 45: return 0x4e800000;         // 2^30
  case 46: return 0x5f000000;         // 2^63
  case 47: return 0x7e7fffff;
  case 48: return 0x7e800000;         // 2^126
  case 49: return 0x7e800001;
  case 50: return 0x7effffff;
  case 51: return 0x7f000000;         // 2^127
  case 52: return 0x7f7fffff;         // FLT_MAX
  case 53: return 0x7f800000;         // inf
  case 54: return 0x7f800001;         // signalling NaN
  case 55: return 0x7fc00000;         // quiet NaN
  case 56: return 0x7fffffff;         // NaN, all ones
  case 57: return 0x3dcccccd;         // 0.1
  case 58: return 0x3e800000;         // 0.25
  case 59: return 0x3f400000;         // 0.75
  case 60: return 0x40a00000;         // 5
  case 61: return 0x00000002;
  case 62: return 0x00800002;
  default: return 0x3f8ccccd;         // 1.1
  }
}

// The vector of special_f32 (lane).
static inline float64 special_vec_f32(void) {
  const int64 lane = as_int64(read_lane_id_4b_b());
  int64 bits = 0;
  for (int k = 0; k < 64; k++)
    bits = v_i32_sel_eq_i32_b(lane, k, (int)special_f32(k), bits);
  return as_float64(bits);
}

// The test value of row r, vector v (0..15), from random values rnd.
static inline float64 input_f32(int r, int v, float64 rnd, float64 special) {
  const uint64 lane = read_lane_id_4b_b();
  const uint64 b = as_uint64(rnd);
  if (r < 256)
    return as_float64((b & 0x807fffff) | ((unsigned)r << 23));
  if (r < 260) {
    unsigned m = r == 256 ? 0 : r == 257 ? 1 : r == 258 ? 0x7fffff : 0x400000;
    uint64 x = ((lane + 64 * (v & 3)) << 23) | m | ((unsigned)((v >> 2) & 1) << 31);
    if (v >= 8)
      x = x ^ (b & 0x3f);
    return as_float64(x);
  }
  if (r == F32_SPECIAL_ROW)
    return as_float64(as_uint64(special) | ((unsigned)(v & 1) << 31));
  if (r < 293) {
    const int i0 = (r - 261) * 1024 + v * 64 - 16384;
    return v_convert_i32_to_f32_b(as_int64(lane) + i0, SW_RHNE) * (1.0f / 1024.0f);
  }
  if (r < 301)
    return rnd * as_float((unsigned)(127 + 4 * (r - 293) - 16) << 23);
  return rnd * as_float((unsigned)(127 + 4 * (r - 301) + 16) << 23);
}

// Every 16-bit pattern: row r (0..511), lane l = r * 128 + l.
static inline ushort128 input_16(int r) {
  return read_lane_id_2b_b() + (unsigned short)(r * 128);
}

// 64 interesting bf16 bit patterns (positive): the upper halves of
// special_f32, with the smallest denormals for k = 1, 2.
static inline unsigned short special_bf16(int k) {
  const unsigned bits = special_f32(k);
  return k == 1 ? 1 : k == 2 ? 2 : (unsigned short)(bits >> 16);
}

// The vector of special_bf16 (lane & 63), negative from lane 64 on.
static inline ushort128 special_vec_bf16(void) {
  const ushort128 lane = read_lane_id_2b_b();
  const ushort128 k = lane & 63;
  ushort128 bits = 0;
  for (int i = 0; i < 64; i++)
    bits = v_u16_sel_eq_u16_b(k, i, special_bf16(i), bits);
  return bits | ((lane & 64) << 9);
}
