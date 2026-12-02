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

#undef __TPC_ON
#undef __TPC_INLINE
#undef __TPC_UNUSED
