//===-- tpc-reduce.c - The code of tpc-reduce.h -------------------*- C -*-===//
//
// The functions that tpc-reduce.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

//===----------------------------------------------------------------------===//
// Shuffle maps
//===----------------------------------------------------------------------===//
// A control byte of SHUFFLE is the source element inside the group (bits
// 0..4), the source group of the dual group (bit 5) and 0x80 to write the
// element. Each map is the same in all four dual groups.

// The maps of LUT tables 287 (32-bit), 140 (16-bit) and 141 (8-bit), indexed
// by lane, as the base reductions load them.
static inline shuffle_mask_results_t __tpc_reduce_lut_maps_32bit(void) {
  shuffle_mask_results_t m = {0};
  const uint64 lane = read_lane_id_4b_b();
  const float128 c12 = v_f32_lookup_2c(lane, 287, 0, (float128){0}, 1, 0);
  m.lut1 = as_uchar256(v_f32_lookup_1c(lane, 287, 0, (float64)0, 1, 0));
  m.lut2 = as_uchar256(c12.v1);
  m.lut3 = as_uchar256(c12.v2);
  return m;
}

static inline shuffle_mask_results_t __tpc_reduce_lut_maps_16bit(void) {
  shuffle_mask_results_t m = {0};
  const uint64 lane = read_lane_id_4b_b();
  const float128 c01 = v_f32_lookup_2c(lane, 140, 0, (float128){0}, 1, 0);
  const float128 c23 = v_f32_lookup_2c(lane + 64, 140, 0, (float128){0}, 1, 0);
  m.lut1 = as_uchar256(c01.v1);
  m.lut2 = as_uchar256(c01.v2);
  m.lut3 = as_uchar256(c23.v1);
  m.lut4 = as_uchar256(c23.v2);
  return m;
}

static inline shuffle_mask_results_t __tpc_reduce_lut_maps_8bit(void) {
  shuffle_mask_results_t m = {0};
  const uint64 lane = read_lane_id_4b_b();
  const float128 c12 = v_f32_lookup_2c(lane, 141, 0, (float128){0}, 1, 0);
  const float128 c34 = v_f32_lookup_2c(lane + 64, 141, 0, (float128){0}, 1, 0);
  m.lut1 = as_uchar256(v_f32_lookup_1c(lane, 141, 0, (float64)0, 1, 0));
  m.lut2 = as_uchar256(c12.v1);
  m.lut3 = as_uchar256(c12.v2);
  m.lut4 = as_uchar256(c34.v1);
  m.lut5 = as_uchar256(c34.v2);
  return m;
}

// The same maps, byte for byte, computed from the lane id as Habana's
// compiler computes them for the _nolut forms: the maps of dual group 0,
// then that dual group copied to the others. Map n + 1 is map n with the bit
// of step n cleared and the bit of step n + 1 flipped: the partner is the
// first element of the partner block, which holds the same value as every
// element of it.

// 32-bit: 8 elements a group, 4 bytes an element. A 32-bit element i is
// predicate bits 4i..4i+3: bits 0..15 are elements 0..3, bits 32..63
// elements 8..15 (group 1 of dual group 0).
static inline shuffle_mask_results_t __tpc_reduce_maps_32bit(void) {
  shuffle_mask_results_t m = {0};
  const bool256 elems0_3 = v_i1_mov_flavor_b(0xFFFF, 0, 0, (bool256){0}, 1, 0);
  const bool256 group1 = v_i1_mov_flavor_b(-1, 1, 0, (bool256){0}, 1, 0);
  // lut1: i ^ 1. Group 1 takes group 0's maps plus the group bit.
  uint64 l1 = read_lane_id_4b_b() * 0x01010101U;
  l1 = v_u32_xor_b(l1, 0x01010101U) + 0x80808080U;
  l1 = v_u32_mov_group_b(l1, 0xFFFFFFFF, SW_GROUP1_EN | SW_DUAL_GROUP0_EN, l1, 1, 0);
  l1 = v_u32_add_vb(l1, 0x20202020U, 0, l1, to_bool64(group1), 0);
  l1 = v_u32_mov_dual_group_all_b(l1, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), (uint64)0, 1, 0);
  // lut3: element 4 for elements 0..3, element 0 for 4..7.
  uint64 l3 = 0x80808080U;
  l3 = v_u32_add_vb(l3, 0x04040404U, 0, l3, to_bool64(elems0_3), 0);
  l3 = v_u32_mov_group_b(l3, 0xFFFFFFFF, SW_GROUP1_EN | SW_DUAL_GROUP0_EN, l3, 1, 0);
  l3 = v_u32_add_vb(l3, 0x20202020U, 0, l3, to_bool64(group1), 0);
  l3 = v_u32_mov_dual_group_all_b(l3, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), (uint64)0, 1, 0);
  // lut2: (i & ~1) ^ 2.
  const uint64 l2 = v_u32_xor_b(v_u32_and_b(l1, 0xFEFEFEFEU), 0x02020202U);
  m.lut1 = as_uchar256(l1);
  m.lut2 = as_uchar256(l2);
  m.lut3 = as_uchar256(l3);
  return m;
}

// 16-bit: 16 elements a group, 2 bytes an element; predicate bits 32..63
// are elements 16..31 (group 1 of dual group 0).
static inline shuffle_mask_results_t __tpc_reduce_maps_16bit(void) {
  shuffle_mask_results_t m = {0};
  const bool256 group1 = v_i1_mov_flavor_b(-1, 1, 0, (bool256){0}, 1, 0);
  const ushort128 lane = read_lane_id_2b_b();
  ushort128 l1 = v_u16_shl_b(lane, 8) + lane;
  l1 = v_u16_xor_b(l1, 0x0101) + 0x8080;
  l1 = v_u16_mov_group_b(l1, 0xFFFFFFFF, SW_GROUP1_EN | SW_DUAL_GROUP0_EN, l1, 1, 0);
  l1 = v_u16_add_vb(l1, 0x2020, 0, l1, to_bool128(group1), 0);
  l1 = v_u16_mov_dual_group_all_b(l1, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), (ushort128)0, 1, 0);
  const ushort128 l2 = v_u16_xor_b(v_u16_and_b(l1, 0xFEFE), 0x0202);
  const ushort128 l3 = v_u16_xor_b(v_u16_and_b(l2, 0xFDFD), 0x0404);
  const ushort128 l4 = v_u16_xor_b(v_u16_and_b(l3, 0xFBFB), 0x0808);
  m.lut1 = as_uchar256(l1);
  m.lut2 = as_uchar256(l2);
  m.lut3 = as_uchar256(l3);
  m.lut4 = as_uchar256(l4);
  return m;
}

// 8-bit: 32 elements a group, so the lane id's bit 5 is the group bit. lut2
// also takes the upper half of group 0's map into group 1, as Habana's does.
static inline shuffle_mask_results_t __tpc_reduce_maps_8bit(void) {
  shuffle_mask_results_t m = {0};
  uchar256 l1 = read_lane_id_1b_b() + (unsigned char)0x80;
  l1 = v_u8_xor_b(l1, 1);
  l1 = v_u8_mov_dual_group_all_b(l1, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), (uchar256)0, 1, 0);
  uchar256 l2 = v_u8_xor_b(v_u8_and_b(l1, 0xFE), 2);
  const uchar256 l3 = v_u8_xor_b(v_u8_and_b(l2, 0xFD), 4);
  l2 = v_u8_mov_group_b(l2, 0xFFFF0000,
                        SW_GROUP1_EN | SW_DUAL_GROUP0_EN | SW_DUAL_GROUP1_EN |
                            SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,
                        l2, 1, 0);
  l2 = v_u8_mov_dual_group_all_b(l2, 0xFFFFFFFF, 0, 0, 0, 0, MkWrA(3, 3, 3, 3), l2, 1, 0);
  m.lut1 = l1;
  m.lut2 = l2;
  m.lut3 = l3;
  m.lut4 = v_u8_xor_b(v_u8_and_b(l3, 0xFB), 8);
  m.lut5 = v_u8_xor_b(v_u8_and_b(l3, 0xF0), 16);
  return m;
}

//===----------------------------------------------------------------------===//
// Reduction steps
//===----------------------------------------------------------------------===//
// __tpc_reduce_<T>_<OP>(x, maps) reduces x with the given maps: N = 3, 4 or
// 5 shuffle steps for 32-, 16- or 8-bit elements. OP(x, partner) keeps x as
// the first operand at every step; SW is the switches of OP.

#define __TPC_RED_OP(T, OP, SW) x = v_##T##_##OP##_b(x, t, SW);
#define __TPC_RED_SHUFFLE(T, OP, SW, LUT)                                      \
  t = v_##T##_shuffle_b(x, m.LUT, 0, t, 1, 0);                                 \
  __TPC_RED_OP(T, OP, SW)
#define __TPC_RED_SHUFFLES_3(T, OP, SW)                                        \
  __TPC_RED_SHUFFLE(T, OP, SW, lut1)                                           \
  __TPC_RED_SHUFFLE(T, OP, SW, lut2)                                           \
  __TPC_RED_SHUFFLE(T, OP, SW, lut3)
#define __TPC_RED_SHUFFLES_4(T, OP, SW)                                        \
  __TPC_RED_SHUFFLES_3(T, OP, SW)                                              \
  __TPC_RED_SHUFFLE(T, OP, SW, lut4)
#define __TPC_RED_SHUFFLES_5(T, OP, SW)                                        \
  __TPC_RED_SHUFFLES_4(T, OP, SW)                                              \
  __TPC_RED_SHUFFLE(T, OP, SW, lut5)

#define __TPC_REDUCE(T, VT, OP, SW, N)                                         \
  static inline VT __tpc_reduce_##T##_##OP(VT x, const shuffle_mask_results_t m) { \
    VT t = (VT)0;                                                              \
    t = v_##T##_mov_dual_group_all_b(x, 0xFFFFFFFF, 1, 0, 3, 2,                \
                                     MkWrA(3, 3, 3, 3), t, 1, 0);              \
    __TPC_RED_OP(T, OP, SW)                                                    \
    t = v_##T##_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 3, 0, 1,                \
                                     MkWrA(3, 3, 3, 3), t, 1, 0);              \
    __TPC_RED_OP(T, OP, SW)                                                    \
    t = v_##T##_mov_group_b(x, 0xFFFFFFFF,                                     \
                            SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN |  \
                                SW_DUAL_GROUP1_EN | SW_DUAL_GROUP2_EN |        \
                                SW_DUAL_GROUP3_EN,                             \
                            t, 1, 0);                                          \
    __TPC_RED_OP(T, OP, SW)                                                    \
    __TPC_RED_SHUFFLES_##N(T, OP, SW)                                          \
    return x;                                                                  \
  }

__TPC_REDUCE(f32, float64, add, 0, 3)
__TPC_REDUCE(f32, float64, mul, 0, 3)
__TPC_REDUCE(f32, float64, min, 0, 3)
__TPC_REDUCE(f32, float64, max, 0, 3)
__TPC_REDUCE(i32, int64, add, 0, 3)
__TPC_REDUCE(i32, int64, min, 0, 3)
__TPC_REDUCE(i32, int64, max, 0, 3)
__TPC_REDUCE(u32, uint64, add, 0, 3)
__TPC_REDUCE(bf16, bfloat128, add, 0, 4)
__TPC_REDUCE(bf16, bfloat128, min, 0, 4)
__TPC_REDUCE(bf16, bfloat128, max, 0, 4)
__TPC_REDUCE(f16, half128, add, 0, 4)
__TPC_REDUCE(f16, half128, min, 0, 4)
__TPC_REDUCE(f16, half128, max, 0, 4)
__TPC_REDUCE(i16, short128, add, 0, 4)
__TPC_REDUCE(i16, short128, min, 0, 4)
__TPC_REDUCE(i16, short128, max, 0, 4)
__TPC_REDUCE(u16, ushort128, add, 0, 4)
__TPC_REDUCE(i8, char256, min, 0, 5)
__TPC_REDUCE(i8, char256, max, 0, 5)
__TPC_REDUCE(u8, uchar256, min, 0, 5)
__TPC_REDUCE(u8, uchar256, max, 0, 5)
__TPC_REDUCE(f8, minifloat256, min, 0, 5)
__TPC_REDUCE(f8, minifloat256, max, 0, 5)
__TPC_REDUCE(h8, minihalf256, min, 0, 5)
__TPC_REDUCE(h8, minihalf256, max, 0, 5)

// i32 sum that saturates at every step (so the result depends on the order
// above, not only on the true sum).
static inline int64 __tpc_reduce_i32_add_sat(int64 x, const shuffle_mask_results_t m) {
  int64 t = 0;
  t = v_i32_mov_dual_group_all_b(x, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(3, 3, 3, 3), t, 1, 0);
  __TPC_RED_OP(i32, add, SW_SAT)
  t = v_i32_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 3, 0, 1, MkWrA(3, 3, 3, 3), t, 1, 0);
  __TPC_RED_OP(i32, add, SW_SAT)
  t = v_i32_mov_group_b(x, 0xFFFFFFFF,
                        SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN |
                            SW_DUAL_GROUP1_EN | SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,
                        t, 1, 0);
  __TPC_RED_OP(i32, add, SW_SAT)
  __TPC_RED_SHUFFLES_3(i32, add, SW_SAT)
  return x;
}

// Two f32 sums at once: a's dual groups 0 and 2 and b's 1 and 3 take the
// first step together, so the rest runs once for both. Result .v1 is the sum
// of a, .v2 the sum of b.
static inline float128 __tpc_reduce_x2_f32_add(float64 a, float64 b, const shuffle_mask_results_t m) {
  float64 t = 0;
  t = v_f32_mov_dual_group_all_b(a, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(3, 3, 3, 3), t, 1, 0);
  float64 x = v_f32_mov_dual_group_all_b(b, 0xFFFFFFFF, 0, 1, 2, 3, MkWrA(0, 3, 0, 3), a, 1, 0);
  t = v_f32_mov_dual_group_all_b(b, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(0, 3, 0, 3), t, 1, 0);
  __TPC_RED_OP(f32, add, 0)
  t = v_f32_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 3, 0, 1, MkWrA(3, 3, 3, 3), t, 1, 0);
  __TPC_RED_OP(f32, add, 0)
  t = v_f32_mov_group_b(x, 0xFFFFFFFF,
                        SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN |
                            SW_DUAL_GROUP1_EN | SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,
                        t, 1, 0);
  __TPC_RED_OP(f32, add, 0)
  __TPC_RED_SHUFFLES_3(f32, add, 0)
  float128 r;
  r.v1 = v_f32_mov_dual_group_all_b(x, 0xFFFFFFFF, 0, 0, 2, 2, MkWrA(3, 3, 3, 3), x, 1, 0);
  r.v2 = v_f32_mov_dual_group_all_b(x, 0xFFFFFFFF, 1, 1, 3, 3, MkWrA(3, 3, 3, 3), x, 1, 0);
  return r;
}

#undef __TPC_REDUCE
#undef __TPC_RED_SHUFFLES_5
#undef __TPC_RED_SHUFFLES_4
#undef __TPC_RED_SHUFFLES_3
#undef __TPC_RED_SHUFFLE
#undef __TPC_RED_OP

//===----------------------------------------------------------------------===//
// F32
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) float64 v_f32_reduce_nolut_add(float64 x) { return __tpc_reduce_f32_add(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_mul(float64 x) { return __tpc_reduce_f32_mul(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_min(float64 x) { return __tpc_reduce_f32_min(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_max(float64 x) { return __tpc_reduce_f32_max(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_noshuffle_add(float64 x, shuffle_mask_results_t mask) { return __tpc_reduce_f32_add(x, mask); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_noshuffle_mul(float64 x, shuffle_mask_results_t mask) { return __tpc_reduce_f32_mul(x, mask); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_noshuffle_min(float64 x, shuffle_mask_results_t mask) { return __tpc_reduce_f32_min(x, mask); }
__attribute__((always_inline)) float64 v_f32_reduce_nolut_noshuffle_max(float64 x, shuffle_mask_results_t mask) { return __tpc_reduce_f32_max(x, mask); }
__attribute__((always_inline)) float128 v_f32_reduce_x2_add(float64 a, float64 b) { return __tpc_reduce_x2_f32_add(a, b, __tpc_reduce_lut_maps_32bit()); }
__attribute__((always_inline)) float128 v_f32_reduce_x2_nolut_add(float64 a, float64 b) { return __tpc_reduce_x2_f32_add(a, b, __tpc_reduce_maps_32bit()); }

//===----------------------------------------------------------------------===//
// I32, U32
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) int64 v_i32_reduce_add_sat(int64 x) { return __tpc_reduce_i32_add_sat(x, __tpc_reduce_lut_maps_32bit()); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_add(int64 x) { return __tpc_reduce_i32_add(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_min(int64 x) { return __tpc_reduce_i32_min(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_max(int64 x) { return __tpc_reduce_i32_max(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_noshuffle_add(int64 x, shuffle_mask_results_t mask) { return __tpc_reduce_i32_add(x, mask); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_noshuffle_min(int64 x, shuffle_mask_results_t mask) { return __tpc_reduce_i32_min(x, mask); }
__attribute__((always_inline)) int64 v_i32_reduce_nolut_noshuffle_max(int64 x, shuffle_mask_results_t mask) { return __tpc_reduce_i32_max(x, mask); }
__attribute__((always_inline)) uint64 v_u32_reduce_nolut_add(uint64 x) { return __tpc_reduce_u32_add(x, __tpc_reduce_maps_32bit()); }
__attribute__((always_inline)) uint64 v_u32_reduce_nolut_noshuffle_add(uint64 x, shuffle_mask_results_t mask) { return __tpc_reduce_u32_add(x, mask); }

//===----------------------------------------------------------------------===//
// BF16, F16
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_add(bfloat128 x) { return __tpc_reduce_bf16_add(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_min(bfloat128 x) { return __tpc_reduce_bf16_min(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_max(bfloat128 x) { return __tpc_reduce_bf16_max(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_noshuffle_add(bfloat128 x, shuffle_mask_results_t mask) { return __tpc_reduce_bf16_add(x, mask); }
__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_noshuffle_min(bfloat128 x, shuffle_mask_results_t mask) { return __tpc_reduce_bf16_min(x, mask); }
__attribute__((always_inline)) bfloat128 v_bf16_reduce_nolut_noshuffle_max(bfloat128 x, shuffle_mask_results_t mask) { return __tpc_reduce_bf16_max(x, mask); }

__attribute__((always_inline)) float64 v_bf16_reduce_to_f32_nolut_add(bfloat128 x) {
  const float128 f = v_convert_bf16_to_f32_all_b(x, 0, (float128){0}, 1, 0);
  return __tpc_reduce_f32_add(v_f32_add_b(f.v1, f.v2), __tpc_reduce_maps_32bit());
}

__attribute__((always_inline)) half128 v_f16_reduce_nolut_add(half128 x) { return __tpc_reduce_f16_add(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) half128 v_f16_reduce_nolut_min(half128 x) { return __tpc_reduce_f16_min(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) half128 v_f16_reduce_nolut_max(half128 x) { return __tpc_reduce_f16_max(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) half128 v_f16_reduce_nolut_noshuffle_add(half128 x, shuffle_mask_results_t mask) { return __tpc_reduce_f16_add(x, mask); }
__attribute__((always_inline)) half128 v_f16_reduce_nolut_noshuffle_min(half128 x, shuffle_mask_results_t mask) { return __tpc_reduce_f16_min(x, mask); }
__attribute__((always_inline)) half128 v_f16_reduce_nolut_noshuffle_max(half128 x, shuffle_mask_results_t mask) { return __tpc_reduce_f16_max(x, mask); }

//===----------------------------------------------------------------------===//
// I16, U16
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) short128 v_i16_reduce_add(short128 x) { return __tpc_reduce_i16_add(x, __tpc_reduce_lut_maps_16bit()); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_add(short128 x) { return __tpc_reduce_i16_add(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_min(short128 x) { return __tpc_reduce_i16_min(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_max(short128 x) { return __tpc_reduce_i16_max(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_noshuffle_add(short128 x, shuffle_mask_results_t mask) { return __tpc_reduce_i16_add(x, mask); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_noshuffle_min(short128 x, shuffle_mask_results_t mask) { return __tpc_reduce_i16_min(x, mask); }
__attribute__((always_inline)) short128 v_i16_reduce_nolut_noshuffle_max(short128 x, shuffle_mask_results_t mask) { return __tpc_reduce_i16_max(x, mask); }
__attribute__((always_inline)) ushort128 v_u16_reduce_nolut_add(ushort128 x) { return __tpc_reduce_u16_add(x, __tpc_reduce_maps_16bit()); }
__attribute__((always_inline)) ushort128 v_u16_reduce_nolut_noshuffle_add(ushort128 x, shuffle_mask_results_t mask) { return __tpc_reduce_u16_add(x, mask); }

//===----------------------------------------------------------------------===//
// I8, U8
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) char256 v_i8_reduce_nolut_min(char256 x) { return __tpc_reduce_i8_min(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) char256 v_i8_reduce_nolut_max(char256 x) { return __tpc_reduce_i8_max(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) char256 v_i8_reduce_nolut_noshuffle_min(char256 x, shuffle_mask_results_t mask) { return __tpc_reduce_i8_min(x, mask); }
__attribute__((always_inline)) char256 v_i8_reduce_nolut_noshuffle_max(char256 x, shuffle_mask_results_t mask) { return __tpc_reduce_i8_max(x, mask); }
__attribute__((always_inline)) uchar256 v_u8_reduce_nolut_min(uchar256 x) { return __tpc_reduce_u8_min(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) uchar256 v_u8_reduce_nolut_max(uchar256 x) { return __tpc_reduce_u8_max(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) uchar256 v_u8_reduce_nolut_noshuffle_min(uchar256 x, shuffle_mask_results_t mask) { return __tpc_reduce_u8_min(x, mask); }
__attribute__((always_inline)) uchar256 v_u8_reduce_nolut_noshuffle_max(uchar256 x, shuffle_mask_results_t mask) { return __tpc_reduce_u8_max(x, mask); }

//===----------------------------------------------------------------------===//
// F8 (fp8 1-4-3), H8 (fp8 1-5-2)
//===----------------------------------------------------------------------===//

__attribute__((always_inline)) minifloat256 v_f8_reduce_min(minifloat256 x) { return __tpc_reduce_f8_min(x, __tpc_reduce_lut_maps_8bit()); }
__attribute__((always_inline)) minifloat256 v_f8_reduce_max(minifloat256 x) { return __tpc_reduce_f8_max(x, __tpc_reduce_lut_maps_8bit()); }
__attribute__((always_inline)) minifloat256 v_f8_reduce_nolut_min(minifloat256 x) { return __tpc_reduce_f8_min(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) minifloat256 v_f8_reduce_nolut_max(minifloat256 x) { return __tpc_reduce_f8_max(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) minihalf256 v_h8_reduce_min(minihalf256 x) { return __tpc_reduce_h8_min(x, __tpc_reduce_lut_maps_8bit()); }
__attribute__((always_inline)) minihalf256 v_h8_reduce_max(minihalf256 x) { return __tpc_reduce_h8_max(x, __tpc_reduce_lut_maps_8bit()); }
__attribute__((always_inline)) minihalf256 v_h8_reduce_nolut_min(minihalf256 x) { return __tpc_reduce_h8_min(x, __tpc_reduce_maps_8bit()); }
__attribute__((always_inline)) minihalf256 v_h8_reduce_nolut_max(minihalf256 x) { return __tpc_reduce_h8_max(x, __tpc_reduce_maps_8bit()); }

