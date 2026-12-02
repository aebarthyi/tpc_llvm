//===-- tpc-int64.c - The code of tpc-int64.h ---------------------*- C -*-===//
//
// The functions that tpc-int64.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file). Arithmetic that may wrap is
// done in ulong, which wraps by definition, as the hardware does.

#define __TPC_UNUSED __attribute__((unused))
#define __TPC_INLINE __attribute__((always_inline))
#define __TPC_ON(predicate, polarity) ((predicate) != (polarity))

/////////////////////////////////// ARITHMETIC ////////////////////////////////////////////////////

__TPC_INLINE long s_i64_add(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (long)((ulong)a + (ulong)b) : income;
}

__TPC_INLINE ulong s_u64_add(ulong a, ulong b, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a + b : income;
}

__TPC_INLINE long s_i64_sub(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (long)((ulong)a - (ulong)b) : income;
}

__TPC_INLINE ulong s_u64_sub(ulong a, ulong b, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a - b : income;
}

__TPC_INLINE long s_i64_mul(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (long)((ulong)a * (ulong)b) : income;
}

__TPC_INLINE ulong s_u64_mul(ulong a, ulong b, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a * b : income;
}

/////////////////////////////////// DIVISION //////////////////////////////////////////////////////
// Knuth's algorithm D on 32-bit words, in the form of Hacker's Delight
// (2nd ed., figures 9-3 and 9-5): the quotient of 32-bit words comes from
// the hardware's 32-bit division, and at most two corrections per 16-bit
// digit make it exact.

// The number of leading zeros of x, for x != 0.
static __TPC_INLINE unsigned __tpc_nlz32(unsigned x) {
  return s_u32_find_first(x, SW_FIND_ONE | SW_MSB);
}

// (u1 * 2^32 + u0) / v for u1 < v, v != 0: the quotient has 32 bits.
static __TPC_INLINE unsigned __tpc_divlu(unsigned u1, unsigned u0, unsigned v) {
  const unsigned b = 65536;
  const unsigned s = __tpc_nlz32(v);
  v <<= s;
  const unsigned vn1 = v >> 16, vn0 = v & 0xffff;
  // u0 >> (32 - s) is not defined for s = 0: shift by 31 - s, then by 1.
  const unsigned un32 = (u1 << s) | ((u0 >> 1) >> (31 - s));
  const unsigned un10 = u0 << s;
  const unsigned un1 = un10 >> 16, un0 = un10 & 0xffff;

  unsigned q1 = un32 / vn1;
  unsigned rhat = un32 - q1 * vn1;
  while (q1 >= b || q1 * vn0 > b * rhat + un1) {
    q1 -= 1;
    rhat += vn1;
    if (rhat >= b)
      break;
  }
  const unsigned un21 = un32 * b + un1 - q1 * v;

  unsigned q0 = un21 / vn1;
  rhat = un21 - q0 * vn1;
  while (q0 >= b || q0 * vn0 > b * rhat + un0) {
    q0 -= 1;
    rhat += vn1;
    if (rhat >= b)
      break;
  }
  return q1 * b + q0;
}

// x / y for y != 0.
static __TPC_INLINE ulong __tpc_udiv64(ulong x, ulong y) {
  const unsigned yhi = (unsigned)(y >> 32);
  if (yhi == 0) {
    const unsigned v = (unsigned)y;
    const unsigned xhi = (unsigned)(x >> 32);
    const unsigned q1 = xhi / v;
    const unsigned k = xhi - q1 * v;
    return ((ulong)q1 << 32) | __tpc_divlu(k, (unsigned)x, v);
  }
  // y has 33 bits or more, so the quotient has 32 bits or less: estimate it
  // from the top 32 bits of y, then correct by one.
  const unsigned n = __tpc_nlz32(yhi);
  const unsigned v1 = (unsigned)((y << n) >> 32);
  const ulong u1 = x >> 1;
  const unsigned q1 = __tpc_divlu((unsigned)(u1 >> 32), (unsigned)u1, v1);
  ulong q0 = ((ulong)q1 << n) >> 31;
  if (q0 != 0)
    q0 -= 1;
  if (x - q0 * y >= y)
    q0 += 1;
  return q0;
}

__TPC_INLINE ulong s_u64_div(ulong x, ulong y, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  // Division by 0: Habana's results.
  const ulong q = y == 0 ? (x == 0 ? 1 : ~0UL) : __tpc_udiv64(x, y);
  return __TPC_ON(predicate, polarity) ? q : income;
}

/////////////////////////////////// MINIMUM, MAXIMUM, ABS /////////////////////////////////////////

__TPC_INLINE long s_i64_min(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (a < b ? a : b) : income;
}

__TPC_INLINE ulong s_u64_min(ulong a, ulong b, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (a < b ? a : b) : income;
}

__TPC_INLINE long s_i64_max(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (a > b ? a : b) : income;
}

__TPC_INLINE ulong s_u64_max(ulong a, ulong b, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (a > b ? a : b) : income;
}

__TPC_INLINE long s_i64_abs(long a, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? (long)(a < 0 ? -(ulong)a : (ulong)a) : income;
}

/////////////////////////////////// COMPARES //////////////////////////////////////////////////////

#define __TPC_CMP(NAME, T, OP)                                                 \
  __TPC_INLINE bool NAME(T a, T b, __TPC_UNUSED int switches, bool income,     \
                         bool predicate, bool polarity) {                      \
    return __TPC_ON(predicate, polarity) ? a OP b : income;                    \
  }

__TPC_CMP(s_i64_cmp_eq, long, ==)
__TPC_CMP(s_u64_cmp_eq, ulong, ==)
__TPC_CMP(s_i64_cmp_neq, long, !=)
__TPC_CMP(s_u64_cmp_neq, ulong, !=)
__TPC_CMP(s_i64_cmp_less, long, <)
__TPC_CMP(s_u64_cmp_less, ulong, <)
__TPC_CMP(s_i64_cmp_leq, long, <=)
__TPC_CMP(s_u64_cmp_leq, ulong, <=)
__TPC_CMP(s_i64_cmp_grt, long, >)
__TPC_CMP(s_u64_cmp_grt, ulong, >)
__TPC_CMP(s_i64_cmp_geq, long, >=)
__TPC_CMP(s_u64_cmp_geq, ulong, >=)

#undef __TPC_CMP

/////////////////////////////////// LOGIC AND MOVES ///////////////////////////////////////////////

__TPC_INLINE long s_i64_and(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a & b : income;
}

__TPC_INLINE long s_i64_or(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a | b : income;
}

__TPC_INLINE long s_i64_xor(long a, long b, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a ^ b : income;
}

__TPC_INLINE long s_i64_not(long a, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? ~a : income;
}

__TPC_INLINE long s_i64_mov(long a, __TPC_UNUSED int switches, long income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a : income;
}

__TPC_INLINE ulong s_u64_mov(ulong a, __TPC_UNUSED int switches, ulong income, bool predicate, bool polarity) {
  return __TPC_ON(predicate, polarity) ? a : income;
}

/////////////////////////////////// GLOBAL LOADS AND STORES ///////////////////////////////////////

// The first load steps the address by the increment in the switches (bits
// 0-2; SW_INC_4 when there is none), the second reads there. The switches
// of a builtin must be constants, hence one call per increment, which
// folds away when the switches are constant.
static __TPC_INLINE ulong __tpc_ld_g_64(__global void *addr, int switches, ulong income, bool predicate, bool polarity) {
  __global int *p = (__global int *)addr;
  const int lo_income = (int)income;
  // The polarity of a builtin must be a constant.
  const bool on = __TPC_ON(predicate, polarity);
  int lo;
  switch (switches & 7) {
  case SW_INC_1:
    lo = s_i32_ld_g_inc(&p, SW_INC_1, lo_income, on, 0);
    break;
  case SW_INC_2:
    lo = s_i32_ld_g_inc(&p, SW_INC_2, lo_income, on, 0);
    break;
  case SW_INC_8:
    lo = s_i32_ld_g_inc(&p, SW_INC_8, lo_income, on, 0);
    break;
  default:
    lo = s_i32_ld_g_inc(&p, SW_INC_4, lo_income, on, 0);
    break;
  }
  const int hi = s_i32_ld_g(p, 0, (int)(income >> 32), on, 0);
  return ((ulong)(unsigned)hi << 32) | (unsigned)lo;
}

__TPC_INLINE long s_i64_ld_g_b(__global void *addr, int switches, long income, bool predicate, bool polarity) {
  return (long)__tpc_ld_g_64(addr, switches, (ulong)income, predicate, polarity);
}

__TPC_INLINE ulong s_u64_ld_g_b(__global void *addr, int switches, ulong income, bool predicate, bool polarity) {
  return __tpc_ld_g_64(addr, switches, income, predicate, polarity);
}

static __TPC_INLINE void __tpc_st_g_64(__global void *addr, ulong value, bool predicate, bool polarity) {
  __global int *p = (__global int *)addr;
  // The polarity of a builtin must be a constant.
  const bool on = __TPC_ON(predicate, polarity);
  s_i32_st_g_inc(&p, (int)value, SW_INC_4, on, 0);
  s_i32_st_g(p, (int)(value >> 32), 0, on, 0);
}

__TPC_INLINE void s_i64_st_g_emulate(__global void *addr, long value, __TPC_UNUSED int switches, const bool predicate, const bool polarity) {
  __tpc_st_g_64(addr, (ulong)value, predicate, polarity);
}

__TPC_INLINE void s_u64_st_g_emulate(__global void *addr, ulong value, __TPC_UNUSED int switches, const bool predicate, const bool polarity) {
  __tpc_st_g_64(addr, value, predicate, polarity);
}

/////////////////////////////////// VECTORS ///////////////////////////////////
// An ll32 or ull32 is worked on as a uint64 (__U), the low word of element K
// in lane 2K and its high word in lane 2K + 1. Where a result is one of
// Habana's library for any input, the steps are the same as there: the
// shuffle controls, which carry and which lane gets what.

#define __U(x) ((uint64)(x))

// The lane number, 0 to 63, and the lanes of the low or the high words.
static __TPC_INLINE uint64 __tpc_lane(void) { return read_lane_id_4b_b(); }
static __TPC_INLINE bool64 __tpc_lo_lanes(uint64 lane) {
  return v_u32_cmp_eq_b(lane & 1, 0, 0, to_bool64((bool256){0}), 1, 0);
}
static __TPC_INLINE bool64 __tpc_hi_lanes(uint64 lane) {
  return v_u32_cmp_eq_b(lane & 1, 1, 0, to_bool64((bool256){0}), 1, 0);
}

// SHUFFLE controls of 32-bit lanes: lane L of a 64-byte group takes lane
// L - 1 (UP: a low word's carry goes to the high word), L + 1 (DOWN), or
// L ^ 1 (SWAP: the words of each element change places). Each byte of a
// lane has the control.
static __TPC_INLINE uchar256 __tpc_ctl(uint64 b) {
  return (uchar256)(b * 0x01010101u);
}
static __TPC_INLINE uchar256 __tpc_ctl_up(uint64 lane) {
  const uint64 l = lane & 15;
  return __tpc_ctl(0x80 | (((l + 1) & 8) << 2) | ((l + 7) & 7));
}
static __TPC_INLINE uchar256 __tpc_ctl_down(uint64 lane) {
  const uint64 l = lane & 15;
  return __tpc_ctl(0x80 | (((l + 15) & 8) << 2) | ((l + 1) & 7));
}
static __TPC_INLINE uchar256 __tpc_ctl_swap(uint64 lane) {
  const uint64 l = lane & 15;
  return __tpc_ctl(0x80 | ((l & 8) << 2) | ((l & 7) ^ 1));
}
static __TPC_INLINE uint64 __tpc_shuffle(uint64 x, uchar256 ctl) {
  return v_u32_shuffle_b(x, ctl, 0, x, 1, 0);
}

// x + y and its carries: up(1 where the low word wrapped) + (x + y).
static __TPC_INLINE uint64 __tpc_add64(uint64 x, uint64 y, uint64 lane) {
  const uint64 s = x + y;
  const uint64 c = v_u32_sel_less_u32_vb(s, x, 1, 0, 0, 0, __tpc_lo_lanes(lane), 0);
  return __tpc_shuffle(c, __tpc_ctl_up(lane)) + s;
}

// 1 in the low lanes where x < y (the borrow of x - y), 0 elsewhere.
static __TPC_INLINE uint64 __tpc_borrow(uint64 x, uint64 y, uint64 lane) {
  return v_u32_sel_less_u32_vb(x, y, 1, 0, 0, 0, __tpc_lo_lanes(lane), 0);
}

// A vector predicate on where predicate != polarity: the polarity of a
// builtin must be a constant (and a select of predicates on a variable
// cannot be selected: a predicated move).
static __TPC_INLINE bool64 __tpc_vpred(bool32 predicate, bool polarity) {
  const bool256 p = from_bool32(predicate);
  return to_bool64(v_i1_mov_b(~p, 0, p, polarity, 0));
}

__TPC_INLINE ull32 v_u64_add_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ull32)__tpc_add64(__U(a), __U(b), __tpc_lane());
}

__TPC_INLINE ll32 v_i64_add_b(ll32 a, ll32 b, int switches, ll32 income, bool predicate, bool polarity) {
  return (ll32)v_u64_add_b((ull32)a, (ull32)b, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_add_vb(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  const uint64 lane = __tpc_lane();
  const uint64 s = __U(a) + __U(b);
  const uint64 c = v_u32_sel_less_u32_vb(s, __U(a), 1, 0, 0, 0, __tpc_lo_lanes(lane), 0);
  return (ull32)v_u32_add_vb(s, __tpc_shuffle(c, __tpc_ctl_up(lane)), 0, __U(income),
                             __tpc_vpred(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_add_vb(ll32 a, ll32 b, int switches, ll32 income, bool32 predicate, bool polarity) {
  return (ll32)v_u64_add_vb((ull32)a, (ull32)b, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_sub_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  const uint64 lane = __tpc_lane();
  const uint64 bw = __tpc_borrow(__U(a), __U(b), lane);
  return (ull32)((__U(a) - __U(b)) - __tpc_shuffle(bw, __tpc_ctl_up(lane)));
}

__TPC_INLINE ull32 v_u64_sub_vb(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  const uint64 lane = __tpc_lane();
  const uint64 bw = __tpc_borrow(__U(a), __U(b), lane);
  return (ull32)v_u32_sub_vb(__U(a) - __U(b), __tpc_shuffle(bw, __tpc_ctl_up(lane)), 0,
                             __U(income), __tpc_vpred(predicate, polarity), 0);
}

// ~a + 1, the 1 in the low lanes.
static __TPC_INLINE uint64 __tpc_neg64(uint64 a, uint64 lane) {
  const uint64 one = v_u32_sel_eq_u32_b(lane & 1, 0, 1, 0, 0, 0, 1, 0);
  return __tpc_add64(~a, one, lane);
}

__TPC_INLINE ll32 v_i64_neg_b(ll32 a, __TPC_UNUSED int switches, ll32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ll32)__tpc_neg64(__U(a), __tpc_lane());
}

__TPC_INLINE ull32 v_i64_abs_b(ull32 a, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  const uint64 lane = __tpc_lane();
  // 1 in both lanes of a negative element.
  const uint64 hi = v_u32_mov_vb(__U(a), 0, 0, __tpc_hi_lanes(lane), 0);
  const bool64 sign = v_u32_cmp_eq_b(hi & 0x80000000u, 0x80000000u, 0, to_bool64((bool256){0}), 1, 0);
  const uint64 s = v_u32_mov_vb(1, 0, 0, sign, 0);
  const uint64 s2 = __tpc_shuffle(s, __tpc_ctl_down(lane)) + s;
  const bool64 neg = v_u32_cmp_eq_b(s2, 1, 0, to_bool64((bool256){0}), 1, 0);
  const uint64 na = v_u32_not_vb(__U(a), 0, __U(a), neg, 0);
  const uint64 one = v_u32_sel_eq_u32_b(lane & 1, 0, 1, 0, 0, 0, 1, 0);
  return (ull32)v_u32_mov_vb(__tpc_add64(na, one, lane), 0, __U(a), neg, 0);
}

// The low 64 bits of a * b: the low lanes the low word of al * bl, the high
// lanes hi(al * bl) + lo(ah * bl) + lo(al * bh).
static __TPC_INLINE uint64 __tpc_mul64(uint64 a, uint64 b, uint64 lane) {
  const uint64 as = v_u32_shuffle_b(a, __tpc_ctl_swap(lane), 0, a, 1, 0);
  const uint128 p = v_u32_mul_b(a, b, 0, (uint128){0}, 1, 0);
  const uint128 q = v_u32_mul_b(as, b, 0, (uint128){0}, 1, 0);
  const uint64 t = q.v1 + p.v2;
  const uint64 h = __tpc_shuffle(t, __tpc_ctl_up(lane)) + q.v1;
  return v_u32_mov_vb(h, 0, p.v1, __tpc_hi_lanes(lane), 0);
}

__TPC_INLINE ull32 v_u64_mul_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ull32)__tpc_mul64(__U(a), __U(b), __tpc_lane());
}

__TPC_INLINE ll32 v_i64_mul_b(ll32 a, ll32 b, int switches, ll32 income, bool predicate, bool polarity) {
  return (ll32)v_u64_mul_b((ull32)a, (ull32)b, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_mul_vb(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  const uint64 m = __tpc_mul64(__U(a), __U(b), __tpc_lane());
  return (ull32)v_u32_mov_vb(m, 0, __U(income), __tpc_vpred(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_mul_vb(ll32 a, ll32 b, int switches, ll32 income, bool32 predicate, bool polarity) {
  return (ll32)v_u64_mul_vb((ull32)a, (ull32)b, switches, (ull32)income, predicate, polarity);
}

// The high 64 bits of the unsigned 128-bit product a * b (v1), and the
// middle sum hi(al * bl) + lo(ah * bl) + lo(al * bh) (v2), whose high word is
// the carry into them.
static __TPC_INLINE uint128 __tpc_mul_hi64(uint64 a, uint64 b, uint64 lane) {
  const bool64 hi = __tpc_hi_lanes(lane);
  const uchar256 swap = __tpc_ctl_swap(lane);
  const uint64 as = v_u32_shuffle_b(a, swap, 0, a, 1, 0);
  const uint128 p = v_u32_mul_b(a, b, 0, (uint128){0}, 1, 0);
  const uint128 q = v_u32_mul_b(as, b, 0, (uint128){0}, 1, 0);
  // In the low lanes (the high lanes 0): the high word's value of the swap,
  // or the low lane's own value.
#define __TPC_SWAP_LO(x) v_u32_shuffle_vb(x, swap, 0, 0, hi, 1)
#define __TPC_OWN_LO(x) v_u32_mov_vb(x, 0, 0, hi, 1)
  // ah * bh as a long, plus hi(al * bh) and hi(ah * bl).
  const uint64 hh = v_u32_shuffle_vb(p.v1, swap, 0, p.v2, hi, 1);
  uint64 t = __tpc_add64(__TPC_SWAP_LO(q.v2), hh, lane);
  t = __tpc_add64(t, __TPC_OWN_LO(q.v2), lane);
  uint64 m = __tpc_add64(__TPC_OWN_LO(p.v2), __TPC_SWAP_LO(q.v1), lane);
  m = __tpc_add64(m, __TPC_OWN_LO(q.v1), lane);
  uint128 r;
  r.v1 = __tpc_add64(t, __TPC_SWAP_LO(m), lane);
  r.v2 = m;
#undef __TPC_SWAP_LO
#undef __TPC_OWN_LO
  return r;
}

__TPC_INLINE ull32 v_u64_mul_round_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ull32)__tpc_mul_hi64(__U(a), __U(b), __tpc_lane()).v1;
}

__TPC_INLINE ll32 v_i64_mul_round_b(ll32 a, ll32 b, __TPC_UNUSED int switches, ll32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  const uint64 lane = __tpc_lane();
  const uint128 hm = __tpc_mul_hi64(__U(a), __U(b), lane);
  // (h << 1) + bit 63 of the product, which is bit 31 of the low word of m.
  const uint64 c = __tpc_shuffle(v_u32_shr_b(hm.v1, 31, 0, 0, 1, 0), __tpc_ctl_up(lane));
  const uint64 h2 = v_u32_shl_b(hm.v1, 1, 0, 0, 1, 0);
  const uint64 h3 = v_u32_or_vb(h2, c, 0, h2, __tpc_hi_lanes(lane), 0);
  return (ll32)__tpc_add64(h3, v_u32_shr_b(hm.v2, 31, 0, 0, 1, 0), lane);
}

/////////////////////////////////// VECTOR COMPARES ///////////////////////////
// An unsigned compare of elements: the 32-bit compares of the words, the
// high word deciding unless equal; the result goes to both lanes, so each
// element has 8 equal predicate bits. lt and le are the strict and the
// non-strict compare (a < b, a <= b, or a > b, a >= b).
static __TPC_INLINE bool256 __tpc_cmp64(bool64 lt, bool64 le, uint64 lane) {
  const uint64 l = v_u32_mov_vb(1, 0, 0, lt, 0);
  const uint64 e = v_u32_mov_vb(1, 0, 0, le, 0);
  uint64 r = (__tpc_shuffle(l, __tpc_ctl_up(lane)) & e) | l;
  r = v_u32_mov_vb(0, 0, r, __tpc_hi_lanes(lane), 1);
  r = __tpc_shuffle(r, __tpc_ctl_down(lane)) | r;
  return from_bool64(v_u32_cmp_eq_b(r, 1, 0, to_bool64((bool256){0}), 1, 0));
}

#define __TPC_B64 to_bool64((bool256){0})

static __TPC_INLINE bool256 __tpc_less64(uint64 a, uint64 b, uint64 lane) {
  return __tpc_cmp64(v_u32_cmp_less_b(a, b, 0, __TPC_B64, 1, 0), v_u32_cmp_leq_b(a, b, 0, __TPC_B64, 1, 0), lane);
}

static __TPC_INLINE bool256 __tpc_grt64(uint64 a, uint64 b, uint64 lane) {
  return __tpc_cmp64(v_u32_cmp_grt_b(a, b, 0, __TPC_B64, 1, 0), v_u32_cmp_geq_b(a, b, 0, __TPC_B64, 1, 0), lane);
}

static __TPC_INLINE bool256 __tpc_eq64(uint64 a, uint64 b, uint64 lane) {
  const uint64 e = v_u32_mov_vb(1, 0, 0, v_u32_cmp_eq_b(a, b, 0, __TPC_B64, 1, 0), 0);
  const uint64 r = v_u32_shuffle_b(e, __tpc_ctl_swap(lane), 0, e, 1, 0) & e;
  return from_bool64(v_u32_cmp_eq_b(r, 1, 0, __TPC_B64, 1, 0));
}

// Kind: 0 eq, 1 less, 2 leq, 3 grt, 4 geq.
static __TPC_INLINE bool256 __tpc_compare64(int kind, ull32 a, ull32 b) {
  const uint64 lane = __tpc_lane();
  switch (kind) {
  case 0:
    return __tpc_eq64(__U(a), __U(b), lane);
  case 1:
    return __tpc_less64(__U(a), __U(b), lane);
  case 2:
    return ~__tpc_grt64(__U(a), __U(b), lane);
  case 3:
    return __tpc_grt64(__U(a), __U(b), lane);
  default:
    return ~__tpc_less64(__U(a), __U(b), lane);
  }
}

static __TPC_INLINE bool32 __tpc_cmp_b(int kind, ull32 a, ull32 b, bool32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return to_bool32(__tpc_compare64(kind, a, b));
}

static __TPC_INLINE bool32 __tpc_cmp_vb(int kind, ull32 a, ull32 b, bool32 income, bool32 predicate, bool polarity) {
  return to_bool32(v_i1_mov_vb(__tpc_compare64(kind, a, b), 0, from_bool32(income),
                               from_bool64(__tpc_vpred(predicate, polarity)), 0));
}

#define __TPC_CMP(NAME, KIND)                                                                                \
  __TPC_INLINE bool32 v_u64_##NAME##_b(ull32 a, ull32 b, __TPC_UNUSED int switches, bool32 income,         \
                                       bool predicate, bool polarity) {                                     \
    return __tpc_cmp_b(KIND, a, b, income, predicate, polarity);                                            \
  }                                                                                                         \
  __TPC_INLINE bool32 v_u64_##NAME##_vb(ull32 a, ull32 b, __TPC_UNUSED int switches, bool32 income,        \
                                        bool32 predicate, bool polarity) {                                  \
    return __tpc_cmp_vb(KIND, a, b, income, predicate, polarity);                                           \
  }                                                                                                         \
  __TPC_INLINE ull32 v_u64_sel_##NAME##_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, __TPC_UNUSED int switches, \
                                              ull32 income, bool predicate, bool polarity) {                \
    if (!__TPC_ON(predicate, polarity))                                                                     \
      return income;                                                                                        \
    return (ull32)v_u32_mov_vb(__U(c), 0, __U(d), to_bool64(__tpc_compare64(KIND, a, b)), 0);               \
  }

__TPC_CMP(eq, 0)
__TPC_CMP(less, 1)
__TPC_CMP(leq, 2)
__TPC_CMP(grt, 3)
__TPC_CMP(geq, 4)
#undef __TPC_CMP

__TPC_INLINE ull32 v_u64_min_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ull32)v_u32_mov_vb(__U(a), 0, __U(b), to_bool64(__tpc_compare64(1, a, b)), 0);
}

__TPC_INLINE ull32 v_u64_max_b(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  if (!__TPC_ON(predicate, polarity))
    return income;
  return (ull32)v_u32_mov_vb(__U(a), 0, __U(b), to_bool64(__tpc_compare64(3, a, b)), 0);
}

/////////////////////////////////// VECTOR LOGIC //////////////////////////////

#define __TPC_LOGIC(OP)                                                                                       \
  __TPC_INLINE ull32 v_u64_##OP##_vb(ull32 a, ull32 b, __TPC_UNUSED int switches, ull32 income,              \
                                     bool32 predicate, bool polarity) {                                       \
    return (ull32)v_i32_##OP##_vb((int64)a, (int64)b, 0, (int64)income, __tpc_vpred(predicate, polarity), 0); \
  }                                                                                                           \
  __TPC_INLINE ll32 v_i64_##OP##_vb(ll32 a, ll32 b, __TPC_UNUSED int switches, ll32 income,                  \
                                    bool32 predicate, bool polarity) {                                        \
    return (ll32)v_i32_##OP##_vb((int64)a, (int64)b, 0, (int64)income, __tpc_vpred(predicate, polarity), 0); \
  }

__TPC_LOGIC(and)
__TPC_LOGIC(or)
__TPC_LOGIC(xor)
#undef __TPC_LOGIC

__TPC_INLINE ull32 v_u64_not_vb(ull32 a, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  return (ull32)v_i32_not_vb((int64)a, 0, (int64)income, __tpc_vpred(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_not_vb(ll32 a, __TPC_UNUSED int switches, ll32 income, bool32 predicate, bool polarity) {
  return (ll32)v_i32_not_vb((int64)a, 0, (int64)income, __tpc_vpred(predicate, polarity), 0);
}

/////////////////////////////////// VECTOR SHIFTS /////////////////////////////

__TPC_INLINE ull32 v_u64_shl_b(ull32 a, unsigned int amount) {
  const uint64 lane = __tpc_lane();
  const unsigned n = amount & 63;
  if (n < 32) {
    const uint64 s = v_u32_shl_b(__U(a), n, 0, 0, 1, 0);
    if (n == 0)
      return (ull32)s;
    // The high words get the top bits of the low words.
    const uint64 t = __tpc_shuffle(v_u32_shr_b(__U(a), 32 - n, 0, 0, 1, 0), __tpc_ctl_up(lane));
    return (ull32)v_u32_or_vb(s, t, 0, s, __tpc_hi_lanes(lane), 0);
  }
  const uint64 lo = v_u32_and_vb(__U(a), 0, 0, __U(a), __tpc_hi_lanes(lane), 0);
  return (ull32)__tpc_shuffle(v_u32_shl_b(lo, n - 32, 0, 0, 1, 0), __tpc_ctl_up(lane));
}

__TPC_INLINE ull32 v_u64_shr_b(ull32 a, unsigned int amount) {
  const uint64 lane = __tpc_lane();
  const unsigned n = amount & 63;
  if (n < 32) {
    const uint64 s = v_u32_shr_b(__U(a), n, 0, 0, 1, 0);
    if (n == 0)
      return (ull32)s;
    // The low words get the bottom bits of the high words.
    const uint64 t = __tpc_shuffle(v_u32_shl_b(__U(a), 32 - n, 0, 0, 1, 0), __tpc_ctl_down(lane));
    return (ull32)v_u32_or_vb(s, t, 0, s, __tpc_lo_lanes(lane), 0);
  }
  const uint64 hi = v_u32_and_vb(__U(a), 0, 0, __U(a), __tpc_lo_lanes(lane), 0);
  return (ull32)__tpc_shuffle(v_u32_shr_b(hi, n - 32, 0, 0, 1, 0), __tpc_ctl_down(lane));
}

// The amount of an element, in both lanes: the low lanes get the low word
// of the amount and another element's high word (0 for amounts below 2^32).
static __TPC_INLINE uint64 __tpc_amount(ull32 amount, uint64 lane) {
  return __tpc_shuffle(__U(amount), __tpc_ctl_up(lane)) | __U(amount);
}

__TPC_INLINE ull32 v_u64_shl_vb(ull32 a, ull32 amount) {
  const uint64 lane = __tpc_lane();
  const bool64 hi = __tpc_hi_lanes(lane);
  const uint64 n = __tpc_amount(amount, lane);
  const bool64 lt32 = v_u32_cmp_less_b(n, 32, 0, __TPC_B64, 1, 0);
  // Below 32 (and not 0, where Habana's library puts the low word into the
  // high word).
  const bool64 mix = to_bool64(from_bool64(lt32) & from_bool64(hi) &
                               from_bool64(v_u32_cmp_neq_b(n, 0, 0, __TPC_B64, 1, 0)));
  const uint64 t = __tpc_shuffle(v_u32_shr_b(__U(a), (int64)(32 - n), 0, 0, 1, 0), __tpc_ctl_up(lane));
  uint64 s = v_u32_shl_vb(__U(a), (int64)n, 0, __U(a), lt32, 0);
  s = v_u32_or_vb(s, t, 0, s, mix, 0);
  // From 32.
  uint64 lo = v_u32_and_vb(__U(a), 0, 0, __U(a), hi, 0);
  lo = v_u32_shl_vb(lo, (int64)(n - 32), 0, lo, lt32, 1);
  return (ull32)v_u32_mov_vb(s, 0, __tpc_shuffle(lo, __tpc_ctl_up(lane)), lt32, 0);
}

__TPC_INLINE ull32 v_u64_shr_vb(ull32 a, ull32 amount) {
  const uint64 lane = __tpc_lane();
  const bool64 lo = __tpc_lo_lanes(lane);
  const uint64 n = __tpc_amount(amount, lane);
  const bool64 lt32 = v_u32_cmp_less_b(n, 32, 0, __TPC_B64, 1, 0);
  // Below 32 (and not 0, where Habana's library puts the high word into the
  // low word).
  const bool64 mix = to_bool64(from_bool64(lt32) & from_bool64(lo) &
                               from_bool64(v_u32_cmp_neq_b(n, 0, 0, __TPC_B64, 1, 0)));
  const uint64 t = __tpc_shuffle(v_u32_shl_b(__U(a), (int64)(32 - n), 0, 0, 1, 0), __tpc_ctl_down(lane));
  uint64 s = v_u32_shr_vb(__U(a), (int64)n, 0, __U(a), lt32, 0);
  s = v_u32_or_vb(s, t, 0, s, mix, 0);
  // From 32.
  uint64 hi = v_u32_and_vb(__U(a), 0, 0, __U(a), lo, 0);
  hi = v_u32_shr_vb(hi, (int64)(n - 32), 0, hi, lt32, 1);
  return (ull32)v_u32_mov_vb(s, 0, __tpc_shuffle(hi, __tpc_ctl_down(lane)), lt32, 0);
}

/////////////////////////////////// VECTOR CONSTANTS AND REDUCTIONS ///////////

__TPC_INLINE ull32 v_u64_const_b(__TPC_UNUSED ull32 a, unsigned int high, unsigned int low) {
  return (ull32)v_u32_sel_eq_u32_b(__tpc_lane() & 1, 0, low, high, 0, 0, 1, 0);
}

// The permutations of Habana's reductions, one per step: dual groups 1 0 3 2,
// then 2 3 0 1, the groups, lanes 4 and then 2 apart (in elements: 16, 8, 4,
// 2 and 1 apart). Lanes a step does not write keep the previous step's.
#define __TPC_RED_STEP(K, X, P)                                                                   \
  ((K) == 0   ? v_u32_mov_dual_group_all_b(X, 0xFFFFFFFF, 1, 0, 3, 2, MkWrA(3, 3, 3, 3), 0, 1, 0) \
   : (K) == 1 ? v_u32_mov_dual_group_all_b(X, 0xFFFFFFFF, 2, 3, 0, 1, MkWrA(3, 3, 3, 3), P, 1, 0) \
   : (K) == 2 ? v_u32_mov_group_b(X, 0xFFFFFFFF,                                                   \
                                  SW_GROUP0_EN | SW_GROUP1_EN | SW_DUAL_GROUP0_EN |                 \
                                      SW_DUAL_GROUP1_EN | SW_DUAL_GROUP2_EN | SW_DUAL_GROUP3_EN,    \
                                  P, 1, 0)                                                         \
   : (K) == 3 ? v_u32_shuffle_b(X, (uchar256)(lane + 132), 0, P, 1, 0)                             \
              : v_u32_shuffle_b(X, (uchar256)(lane + 130), 0, P, 1, 0))

__TPC_INLINE ull32 v_u64_reduce_nolut_add(ull32 x) {
  const uint64 lane = __tpc_lane();
  uint64 r = __U(x), p = 0;
  for (int k = 0; k < 5; k++) {
    p = __TPC_RED_STEP(k, r, p);
    r = __tpc_add64(r, p, lane);
  }
  return (ull32)r;
}

__TPC_INLINE ull32 v_u64_reduce_nolut_prod(ull32 x64) {
  const uint64 lane = __tpc_lane();
  uint64 r = __U(x64), p = 0;
  for (int k = 0; k < 5; k++) {
    p = __TPC_RED_STEP(k, r, p);
    r = __tpc_mul64(r, p, lane);
  }
  return (ull32)r;
}
#undef __TPC_RED_STEP

/////////////////////////////////// VECTOR LOADS AND STORES ///////////////////
// A tensor of 32-bit elements, two words per long: ndx[0] counts longs.

static __TPC_INLINE int5 __tpc_ndx64(int5 ndx) {
  ndx[0] *= 2;
  return ndx;
}

__TPC_INLINE ull32 v_u64_ld_tnsr_b(int5 ndx, const signed char tensor, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  return (ull32)v_u32_ld_tnsr_b(__tpc_ndx64(ndx), tensor, 0, __U(income), __TPC_ON(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_ld_tnsr_b(int5 ndx, const signed char tensor, int switches, ll32 income, bool predicate, bool polarity) {
  return (ll32)v_u64_ld_tnsr_b(ndx, tensor, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_ld_tnsr_vb(int5 ndx, char tensor, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  return (ull32)v_u32_ld_tnsr_vb(__tpc_ndx64(ndx), tensor, 0, __U(income), __tpc_vpred(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_ld_tnsr_vb(int5 ndx, char tensor, int switches, ll32 income, bool32 predicate, bool polarity) {
  return (ll32)v_u64_ld_tnsr_vb(ndx, tensor, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_ld_tnsr_partial_b(int5 ndx, char tensor, char size, char offset, __TPC_UNUSED int switches, ull32 income, bool predicate, bool polarity) {
  return (ull32)v_u32_ld_tnsr_partial_b(__tpc_ndx64(ndx), tensor, 2 * size + 1, 2 * offset, 0, __U(income),
                                        __TPC_ON(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_ld_tnsr_partial_b(int5 ndx, char tensor, char size, char offset, int switches, ll32 income, bool predicate, bool polarity) {
  return (ll32)v_u64_ld_tnsr_partial_b(ndx, tensor, size, offset, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_ld_tnsr_partial_vb(int5 ndx, char tensor, char size, char offset, __TPC_UNUSED int switches, ull32 income, bool32 predicate, bool polarity) {
  return (ull32)v_u32_ld_tnsr_partial_vb(__tpc_ndx64(ndx), tensor, 2 * size + 1, 2 * offset, 0, __U(income),
                                         __tpc_vpred(predicate, polarity), 0);
}

__TPC_INLINE ll32 v_i64_ld_tnsr_partial_vb(int5 ndx, char tensor, char size, char offset, int switches, ll32 income, bool32 predicate, bool polarity) {
  return (ll32)v_u64_ld_tnsr_partial_vb(ndx, tensor, size, offset, switches, (ull32)income, predicate, polarity);
}

__TPC_INLINE void v_u64_st_tnsr(int5 ndx, const signed char tensor, ull32 value, __TPC_UNUSED int switches, bool predicate, bool polarity) {
  v_u32_st_tnsr(__tpc_ndx64(ndx), tensor, __U(value), 0, __TPC_ON(predicate, polarity), 0);
}

__TPC_INLINE void v_i64_st_tnsr(int5 ndx, const signed char tensor, ll32 value, int switches, bool predicate, bool polarity) {
  v_u64_st_tnsr(ndx, tensor, (ull32)value, switches, predicate, polarity);
}

__TPC_INLINE ull32 v_u64_ld_g_b(__global void *addr, __TPC_UNUSED int switches, ull32 income, bool predicate) {
  // The low word, then the high word 4 bytes on; each loaded to every lane.
  __global void *p = addr;
  const uint64 lo = v_u32_ld_g_inc_partial_b(&p, 63, 0, SW_INC_4, __U(income), predicate, 0);
  const uint64 hi = v_u32_ld_g(p, 0, __U(income), predicate, 0);
  return (ull32)v_u32_mov_vb(hi, 0, lo, __tpc_hi_lanes(__tpc_lane()), 0);
}

__TPC_INLINE ll32 v_i64_ld_g_b(__global void *addr, int switches, ll32 income, bool predicate) {
  return (ll32)v_u64_ld_g_b(addr, switches, (ull32)income, predicate);
}

#undef __TPC_B64
#undef __U

#undef __TPC_ON
#undef __TPC_INLINE
#undef __TPC_UNUSED
