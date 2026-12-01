//===-- tpc-lane.c - The code of tpc-lane.h -----------------------*- C -*-===//
//
// The functions that tpc-lane.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

// A shuffle control byte: bits 0-4 the source element in its group, bit 5
// the source group in the dual group, bit 7 enable.
#define __TPC_LANE_ENABLE 0x80
#define __TPC_LANE_GROUP 0x20

// Write groups w of each dual group d of v from dual group sd of v, under a
// scalar or a vector predicate.
#define __TPC_LANE_MDG(T, v, s0, s1, s2, s3, w, pred)                          \
  v_##T##_mov_dual_group_all_b(v, 0xFFFFFFFF, s0, s1, s2, s3,                  \
                               MkWrA(w, w, w, w), v, pred)
#define __TPC_LANE_MDG_V(T, v, s0, s1, s2, s3, w, pred)                        \
  v_##T##_mov_dual_group_all_vb(v, 0xFFFFFFFF, s0, s1, s2, s3,                 \
                                MkWrA(w, w, w, w), v, pred)

// Copy dual group group / unit to all four.
#define __TPC_LANE_BROADCAST_DG(T, r, group, unit)                             \
  r = __TPC_LANE_MDG(T, r, 0, 0, 0, 0, 3, group == 0 * (unit));                \
  r = __TPC_LANE_MDG(T, r, 1, 1, 1, 1, 3, group == 1 * (unit));                \
  r = __TPC_LANE_MDG(T, r, 2, 2, 2, 2, 3, group == 2 * (unit));                \
  r = __TPC_LANE_MDG(T, r, 3, 3, 3, 3, 3, group == 3 * (unit));

// Dual group d from dual group d ^ (group / unit).
#define __TPC_LANE_XOR_DG(T, r, group, unit)                                   \
  r = __TPC_LANE_MDG(T, r, 1, 0, 3, 2, 3, group == 1 * (unit));                \
  r = __TPC_LANE_MDG(T, r, 2, 3, 0, 1, 3, group == 2 * (unit));                \
  r = __TPC_LANE_MDG(T, r, 3, 2, 1, 0, 3, group == 3 * (unit));

// After a rotation within the dual groups, move the elements that crossed
// into another dual group: each group of each dual group from the dual group
// 1, 2 or 3 below it, for the lanes that the predicates select.
#define __TPC_LANE_ROTATE_DG(T, r, below0, below1, above1, below2, above2,     \
                             above3)                                           \
  r = __TPC_LANE_MDG_V(T, r, 3, 0, 1, 2, 1, below0);                           \
  r = __TPC_LANE_MDG_V(T, r, 3, 0, 1, 2, 2, below0);                           \
  r = __TPC_LANE_MDG_V(T, r, 2, 3, 0, 1, 1, below1);                           \
  r = __TPC_LANE_MDG_V(T, r, 3, 0, 1, 2, 1, above1);                           \
  r = __TPC_LANE_MDG_V(T, r, 2, 3, 0, 1, 2, below1);                           \
  r = __TPC_LANE_MDG_V(T, r, 3, 0, 1, 2, 2, above1);                           \
  r = __TPC_LANE_MDG_V(T, r, 1, 2, 3, 0, 1, below2);                           \
  r = __TPC_LANE_MDG_V(T, r, 2, 3, 0, 1, 1, above2);                           \
  r = __TPC_LANE_MDG_V(T, r, 1, 2, 3, 0, 2, below2);                           \
  r = __TPC_LANE_MDG_V(T, r, 2, 3, 0, 1, 2, above2);                           \
  r = __TPC_LANE_MDG_V(T, r, 1, 2, 3, 0, 1, above3);                           \
  r = __TPC_LANE_MDG_V(T, r, 1, 2, 3, 0, 2, above3);

////////////////////////////////////////////////////////////////////////////////
/// 32-bit elements: 64 in 4 dual groups of 16, groups of 8
////////////////////////////////////////////////////////////////////////////////

// Every element of the result is x[n & 63].
static inline int64 __tpc_lane_broadcast_32(int64 x, int n) {
  uchar256 control = (unsigned char)((n & 7) | __TPC_LANE_ENABLE);
  control = v_u8_add_b(control, __TPC_LANE_GROUP, 0, control, (n >> 3) & 1);
  int64 r = v_i32_shuffle_b(x, control, 0, x);
  const int group = n & 0x30;
  __TPC_LANE_BROADCAST_DG(i32, r, group, 0x10)
  return r;
}

// Element i of the result is x[(i - s) & 63] for s in 0..64, where low is
// s < 16.
static inline int64 __tpc_lane_rotate_32(int64 x, int s, bool low) {
  // Each byte's element in its dual group.
  const char256 lane = v_i8_ash_b((char256)(read_lane_id_1b_b() & 0x3f), -2);
  // Each element's index in its dual group, in every dual group.
  int64 index = as_int64(read_lane_id_4b_b() & 0xf);
  index = __TPC_LANE_MDG(i32, index, 0, 0, 0, 0, 3, 1);
  const char256 up = v_i8_and_b(v_i8_add_b(lane, (char)s), 8);
  const char256 down = v_i8_and_b(v_i8_sub_b(lane, (char)s), 7);
  const int whole = s & -16, part = s & 0xf;
  const bool64 below0 = v_i32_cmp_less_b(index, s, 0, (bool64){0}, low);
  const bool64 below1 = v_i32_cmp_less_b(index, part, 0, (bool64){0}, whole == 0x10);
  const bool64 above1 = v_i32_cmp_geq_b(index, part, 0, (bool64){0}, whole == 0x10);
  const bool64 below2 = v_i32_cmp_less_b(index, part, 0, (bool64){0}, whole == 0x20);
  const bool64 above2 = v_i32_cmp_geq_b(index, part, 0, (bool64){0}, whole == 0x20);
  const bool64 above3 = v_i32_cmp_geq_b(index, part, 0, (bool64){0}, whole == 0x30);
  const uchar256 control = (uchar256)(v_i8_shl_b(up, 2) | down) | __TPC_LANE_ENABLE;
  int64 r = v_i32_shuffle_b(x, control, 0, x);
  __TPC_LANE_ROTATE_DG(i32, r, below0, below1, above1, below2, above2, above3)
  return r;
}

static inline int64 __tpc_lane_shift_up_32(int64 x, int n) {
  return __tpc_lane_rotate_32(x, n, n < 16);
}

// A rotation down by n is one up by 64 - n (wrapping, not undefined, for any
// n); the condition for the first dual-group moves stays on n, as in Habana's
// -O2 code for a run-time n. Habana's library computes elements - n as a
// signed int and tests it, so for an n near INT_MIN, where that overflows (16-
// and 8-bit elements), its -O0 code and its code for a constant n give another
// rotation than its -O2 code for a run-time n; these functions give the latter
// at every -O level.
static inline int64 __tpc_lane_shift_down_32(int64 x, int n) {
  return __tpc_lane_rotate_32(x, (int)(64u - (unsigned)n), n > 48);
}

// Element i of the result is x[i ^ (n & 63)].
static inline int64 __tpc_lane_xor_32(int64 x, int n) {
  // Each byte's element in its dual group, as a shuffle control.
  const char256 lane = v_i8_ash_b((char256)(read_lane_id_1b_b() & 0x3f), -2);
  const bool256 high = v_i8_cmp_geq_b(lane, 8, 0, (bool256){0});
  char256 control = v_i8_add_vb(v_i8_and_b(lane, 7), __TPC_LANE_GROUP, 0, lane, high);
  // xor the element in the group, then the group in the dual group.
  control = v_i8_xor_b(control, (char)((n & 7) | __TPC_LANE_ENABLE));
  control = v_i8_xor_b(control, __TPC_LANE_GROUP, 0, control, (n >> 3) & 1);
  int64 r = v_i32_shuffle_b(x, (uchar256)control, 0, x);
  const int group = n & 0x30;
  __TPC_LANE_XOR_DG(i32, r, group, 0x10)
  return r;
}

////////////////////////////////////////////////////////////////////////////////
/// 16-bit elements: 128 in 4 dual groups of 32, groups of 16
////////////////////////////////////////////////////////////////////////////////

// Every element of the result is x[n & 127].
static inline short128 __tpc_lane_broadcast_16(short128 x, int n) {
  uchar256 control = (unsigned char)((n & 0xf) | __TPC_LANE_ENABLE);
  control = v_u8_add_b(control, __TPC_LANE_GROUP, 0, control, (n >> 4) & 1);
  short128 r = v_i16_shuffle_b(x, control, 0, x);
  const int group = n & 0x60;
  __TPC_LANE_BROADCAST_DG(i16, r, group, 0x20)
  return r;
}

// Element i of the result is x[(i - s) & 127] for s in 0..128, where low is
// s < 32.
static inline short128 __tpc_lane_rotate_16(short128 x, int s, bool low) {
  // Each byte's element in its dual group.
  const char256 lane = v_i8_ash_b((char256)(read_lane_id_1b_b() & 0x3f), -1);
  // Each element's index in its dual group, in every dual group.
  short128 index = v_i16_and_b(as_short128(read_lane_id_2b_b()), 0x1f);
  index = __TPC_LANE_MDG(i16, index, 0, 0, 0, 0, 3, 1);
  const char256 up = v_i8_and_b(v_i8_add_b(lane, (char)s), 0x10);
  const char256 down = v_i8_and_b(v_i8_sub_b(lane, (char)s), 0xf);
  const int whole = s & -32, part = s & 0x1f;
  const bool128 below0 = v_i16_cmp_less_b(index, (short)s, 0, (bool128){0}, low);
  const bool128 below1 = v_i16_cmp_less_b(index, (short)part, 0, (bool128){0}, whole == 0x20);
  const bool128 above1 = v_i16_cmp_geq_b(index, (short)part, 0, (bool128){0}, whole == 0x20);
  const bool128 below2 = v_i16_cmp_less_b(index, (short)part, 0, (bool128){0}, whole == 0x40);
  const bool128 above2 = v_i16_cmp_geq_b(index, (short)part, 0, (bool128){0}, whole == 0x40);
  const bool128 above3 = v_i16_cmp_geq_b(index, (short)part, 0, (bool128){0}, whole == 0x60);
  const uchar256 control = (uchar256)(v_i8_shl_b(up, 1) | down) | __TPC_LANE_ENABLE;
  short128 r = v_i16_shuffle_b(x, control, 0, x);
  __TPC_LANE_ROTATE_DG(i16, r, below0, below1, above1, below2, above2, above3)
  return r;
}

static inline short128 __tpc_lane_shift_up_16(short128 x, int n) {
  return __tpc_lane_rotate_16(x, n, n < 32);
}

static inline short128 __tpc_lane_shift_down_16(short128 x, int n) {
  return __tpc_lane_rotate_16(x, (int)(128u - (unsigned)n), n > 96);
}

// Element i of the result is x[i ^ (n & 127)].
static inline short128 __tpc_lane_xor_16(short128 x, int n) {
  // Each byte's element in its dual group, as a shuffle control.
  const char256 lane = v_i8_ash_b((char256)(read_lane_id_1b_b() & 0x3f), -1);
  const bool256 high = v_i8_cmp_geq_b(lane, 0x10, 0, (bool256){0});
  char256 control = v_i8_add_vb(v_i8_and_b(lane, 0xf), __TPC_LANE_GROUP, 0, lane, high);
  // xor the element in the group, then the group in the dual group.
  control = v_i8_xor_b(control, (char)((n & 0xf) | __TPC_LANE_ENABLE));
  control = v_i8_xor_b(control, __TPC_LANE_GROUP, 0, control, (n >> 4) & 1);
  short128 r = v_i16_shuffle_b(x, (uchar256)control, 0, x);
  const int group = n & 0x60;
  __TPC_LANE_XOR_DG(i16, r, group, 0x20)
  return r;
}

////////////////////////////////////////////////////////////////////////////////
/// 8-bit elements: 256 in 4 dual groups of 64, groups of 32
////////////////////////////////////////////////////////////////////////////////

// Every element of the result is x[n & 255].
static inline char256 __tpc_lane_broadcast_8(char256 x, int n) {
  const uchar256 control = v_u8_mov_b((unsigned char)((n & 0x3f) | __TPC_LANE_ENABLE));
  char256 r = v_i8_shuffle_b(x, control, 0, x);
  const int group = n & 0xc0;
  __TPC_LANE_BROADCAST_DG(i8, r, group, 0x40)
  return r;
}

// Element i of the result is x[(i - s) & 255] for s in 0..256, where low is
// s < 64.
static inline char256 __tpc_lane_rotate_8(char256 x, int s, bool low) {
  // Each element's index in its dual group, in every dual group.
  const char256 lane = (char256)(read_lane_id_1b_b() & 0x3f);
  const char256 index = __TPC_LANE_MDG(i8, lane, 0, 0, 0, 0, 3, 1);
  const int whole = s & -64;
  const char part = (char)s & 0x3f;
  const char256 down = v_i8_and_b(v_i8_sub_b(lane, (char)s), 0x1f);
  const char256 up = v_i8_and_b(v_i8_add_b(lane, part), 0x20);
  const bool256 below0 = v_i8_cmp_less_b(index, (char)s, 0, (bool256){0}, low);
  const bool256 below1 = v_i8_cmp_less_b(index, part, 0, (bool256){0}, whole == 0x40);
  const bool256 above1 = v_i8_cmp_geq_b(index, part, 0, (bool256){0}, whole == 0x40);
  const bool256 below2 = v_i8_cmp_less_b(index, part, 0, (bool256){0}, whole == 0x80);
  const bool256 above2 = v_i8_cmp_geq_b(index, part, 0, (bool256){0}, whole == 0x80);
  const bool256 above3 = v_i8_cmp_geq_b(index, part, 0, (bool256){0}, whole == 0xc0);
  const uchar256 control = (uchar256)(down | up) | __TPC_LANE_ENABLE;
  char256 r = v_i8_shuffle_b(x, control, 0, x);
  __TPC_LANE_ROTATE_DG(i8, r, below0, below1, above1, below2, above2, above3)
  return r;
}

static inline char256 __tpc_lane_shift_up_8(char256 x, int n) {
  return __tpc_lane_rotate_8(x, n, n < 64);
}

static inline char256 __tpc_lane_shift_down_8(char256 x, int n) {
  return __tpc_lane_rotate_8(x, (int)(256u - (unsigned)n), n > 192);
}

// Element i of the result is x[i ^ (n & 255)].
static inline char256 __tpc_lane_xor_8(char256 x, int n) {
  // Each byte's element in its dual group is already a shuffle control.
  char256 control = (char256)(read_lane_id_1b_b() & 0x3f);
  // xor the element in the group, then the group in the dual group.
  control = v_i8_xor_b(control, (char)((n & 0x1f) | __TPC_LANE_ENABLE));
  control = v_i8_xor_b(control, __TPC_LANE_GROUP, 0, control, (n >> 5) & 1);
  char256 r = v_i8_shuffle_b(x, (uchar256)control, 0, x);
  const int group = n & 0xc0;
  __TPC_LANE_XOR_DG(i8, r, group, 0x40)
  return r;
}

////////////////////////////////////////////////////////////////////////////////
/// The functions of each element type
////////////////////////////////////////////////////////////////////////////////

#define __TPC_LANE_AS(T, x) __builtin_astype((x), T)

__attribute__((always_inline)) int64 v_broadcast_element_i32(int64 x, int N) {
  return __tpc_lane_broadcast_32(x, N);
}
__attribute__((always_inline)) uint64 v_broadcast_element_u32(uint64 x, int N) {
  return as_uint64(__tpc_lane_broadcast_32(as_int64(x), N));
}
__attribute__((always_inline)) short128 v_broadcast_element_i16(short128 x, int N) {
  return __tpc_lane_broadcast_16(x, N);
}
__attribute__((always_inline)) ushort128 v_broadcast_element_u16(ushort128 x, int N) {
  return as_ushort128(__tpc_lane_broadcast_16(as_short128(x), N));
}
__attribute__((always_inline)) bfloat128 v_broadcast_element_bf16(bfloat128 x, int N) {
  return as_bfloat128(__tpc_lane_broadcast_16(as_short128(x), N));
}
__attribute__((always_inline)) half128 v_broadcast_element_f16(half128 x, int N) {
  return as_half128(__tpc_lane_broadcast_16(as_short128(x), N));
}
__attribute__((always_inline)) char256 v_broadcast_element_i8(char256 x, int N) {
  return __tpc_lane_broadcast_8(x, N);
}
__attribute__((always_inline)) uchar256 v_broadcast_element_u8(uchar256 x, int N) {
  return as_uchar256(__tpc_lane_broadcast_8(as_char256(x), N));
}
__attribute__((always_inline)) minifloat256 v_broadcast_element_f8_143(minifloat256 x, int N) {
  return __TPC_LANE_AS(minifloat256, __tpc_lane_broadcast_8(as_char256(x), N));
}
__attribute__((always_inline)) minihalf256 v_broadcast_element_f8_152(minihalf256 x, int N) {
  return __TPC_LANE_AS(minihalf256, __tpc_lane_broadcast_8(as_char256(x), N));
}

__attribute__((always_inline)) int64 v_element_shift_up_i32(int64 x, int N) {
  return __tpc_lane_shift_up_32(x, N);
}
__attribute__((always_inline)) uint64 v_element_shift_up_u32(uint64 x, int N) {
  return as_uint64(__tpc_lane_shift_up_32(as_int64(x), N));
}
__attribute__((always_inline)) short128 v_element_shift_up_i16(short128 x, int N) {
  return __tpc_lane_shift_up_16(x, N);
}
__attribute__((always_inline)) ushort128 v_element_shift_up_u16(ushort128 x, int N) {
  return as_ushort128(__tpc_lane_shift_up_16(as_short128(x), N));
}
__attribute__((always_inline)) bfloat128 v_element_shift_up_bf16(bfloat128 x, int N) {
  return as_bfloat128(__tpc_lane_shift_up_16(as_short128(x), N));
}
__attribute__((always_inline)) half128 v_element_shift_up_f16(half128 x, int N) {
  return as_half128(__tpc_lane_shift_up_16(as_short128(x), N));
}
__attribute__((always_inline)) char256 v_element_shift_up_i8(char256 x, int N) {
  return __tpc_lane_shift_up_8(x, N);
}
__attribute__((always_inline)) uchar256 v_element_shift_up_u8(uchar256 x, int N) {
  return as_uchar256(__tpc_lane_shift_up_8(as_char256(x), N));
}

__attribute__((always_inline)) int64 v_element_shift_down_i32(int64 x, int N) {
  return __tpc_lane_shift_down_32(x, N);
}
__attribute__((always_inline)) uint64 v_element_shift_down_u32(uint64 x, int N) {
  return as_uint64(__tpc_lane_shift_down_32(as_int64(x), N));
}
__attribute__((always_inline)) float64 v_element_shift_down_f32(float64 x, int N) {
  return as_float64(__tpc_lane_shift_down_32(as_int64(x), N));
}
__attribute__((always_inline)) short128 v_element_shift_down_i16(short128 x, int N) {
  return __tpc_lane_shift_down_16(x, N);
}
__attribute__((always_inline)) ushort128 v_element_shift_down_u16(ushort128 x, int N) {
  return as_ushort128(__tpc_lane_shift_down_16(as_short128(x), N));
}
__attribute__((always_inline)) bfloat128 v_element_shift_down_bf16(bfloat128 x, int N) {
  return as_bfloat128(__tpc_lane_shift_down_16(as_short128(x), N));
}
__attribute__((always_inline)) half128 v_element_shift_down_f16(half128 x, int N) {
  return as_half128(__tpc_lane_shift_down_16(as_short128(x), N));
}
__attribute__((always_inline)) char256 v_element_shift_down_i8(char256 x, int N) {
  return __tpc_lane_shift_down_8(x, N);
}
__attribute__((always_inline)) uchar256 v_element_shift_down_u8(uchar256 x, int N) {
  return as_uchar256(__tpc_lane_shift_down_8(as_char256(x), N));
}

__attribute__((always_inline)) int64 v_element_shift_xor_i32(int64 x, int N) {
  return __tpc_lane_xor_32(x, N);
}
__attribute__((always_inline)) uint64 v_element_shift_xor_u32(uint64 x, int N) {
  return as_uint64(__tpc_lane_xor_32(as_int64(x), N));
}
__attribute__((always_inline)) float64 v_element_shift_xor_f32(float64 x, int N) {
  return as_float64(__tpc_lane_xor_32(as_int64(x), N));
}
__attribute__((always_inline)) short128 v_element_shift_xor_i16(short128 x, int N) {
  return __tpc_lane_xor_16(x, N);
}
__attribute__((always_inline)) ushort128 v_element_shift_xor_u16(ushort128 x, int N) {
  return as_ushort128(__tpc_lane_xor_16(as_short128(x), N));
}
__attribute__((always_inline)) bfloat128 v_element_shift_xor_bf16(bfloat128 x, int N) {
  return as_bfloat128(__tpc_lane_xor_16(as_short128(x), N));
}
__attribute__((always_inline)) half128 v_element_shift_xor_f16(half128 x, int N) {
  return as_half128(__tpc_lane_xor_16(as_short128(x), N));
}
__attribute__((always_inline)) char256 v_element_shift_xor_i8(char256 x, int N) {
  return __tpc_lane_xor_8(x, N);
}
__attribute__((always_inline)) uchar256 v_element_shift_xor_u8(uchar256 x, int N) {
  return as_uchar256(__tpc_lane_xor_8(as_char256(x), N));
}

#undef __TPC_LANE_AS
#undef __TPC_LANE_XOR_DG
#undef __TPC_LANE_ROTATE_DG
#undef __TPC_LANE_BROADCAST_DG
#undef __TPC_LANE_MDG_V
#undef __TPC_LANE_MDG
#undef __TPC_LANE_GROUP
#undef __TPC_LANE_ENABLE

