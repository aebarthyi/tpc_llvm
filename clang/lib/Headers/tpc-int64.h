//===-- tpc-int64.h - Scalar 64-bit integer functions -------------*- C -*-===//
//
// Functions on scalar long and ulong values (8 bytes): arithmetic, compares,
// minimum and maximum, logic, and loads and stores of a long in global
// memory. Included by tpc-special.h.
//
// Each function returns its result where predicate != polarity and income
// otherwise. As in Habana's library, the switches are not used, except by
// the loads (the increment, see s_i64_ld_g_b).
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-int64.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_INT64_H_INCLUDED)
#define TPC_INT64_H_INCLUDED

// a + b, a - b and a * b, the low 64 bits.
long s_i64_add(long a, long b, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_add(ulong a, ulong b, int switches, ulong income, bool predicate,
                bool polarity);
long s_i64_sub(long a, long b, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_sub(ulong a, ulong b, int switches, ulong income, bool predicate,
                bool polarity);
long s_i64_mul(long a, long b, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_mul(ulong a, ulong b, int switches, ulong income, bool predicate,
                bool polarity);

// x / y, exact for every x and y. Division by 0 gives Habana's results: 1
// for 0 / 0, all ones otherwise. Habana's library returns wrong quotients
// above about 2^43 (2^63 / 1 = 0x7fffffffffe00001); this one does not.
ulong s_u64_div(ulong x, ulong y, int switches, ulong income, bool predicate,
                bool polarity);

long s_i64_min(long a, long b, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_min(ulong a, ulong b, int switches, ulong income, bool predicate,
                bool polarity);
long s_i64_max(long a, long b, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_max(ulong a, ulong b, int switches, ulong income, bool predicate,
                bool polarity);

// |a|; the minimum long stays negative.
long s_i64_abs(long a, int switches, long income, bool predicate,
               bool polarity);

bool s_i64_cmp_eq(long a, long b, int switches, bool income, bool predicate,
                  bool polarity);
bool s_u64_cmp_eq(ulong a, ulong b, int switches, bool income, bool predicate,
                  bool polarity);
bool s_i64_cmp_neq(long a, long b, int switches, bool income, bool predicate,
                   bool polarity);
bool s_u64_cmp_neq(ulong a, ulong b, int switches, bool income,
                   bool predicate, bool polarity);
bool s_i64_cmp_less(long a, long b, int switches, bool income, bool predicate,
                    bool polarity);
bool s_u64_cmp_less(ulong a, ulong b, int switches, bool income,
                    bool predicate, bool polarity);
bool s_i64_cmp_leq(long a, long b, int switches, bool income, bool predicate,
                   bool polarity);
bool s_u64_cmp_leq(ulong a, ulong b, int switches, bool income,
                   bool predicate, bool polarity);
bool s_i64_cmp_grt(long a, long b, int switches, bool income, bool predicate,
                   bool polarity);
bool s_u64_cmp_grt(ulong a, ulong b, int switches, bool income,
                   bool predicate, bool polarity);
bool s_i64_cmp_geq(long a, long b, int switches, bool income, bool predicate,
                   bool polarity);
bool s_u64_cmp_geq(ulong a, ulong b, int switches, bool income,
                   bool predicate, bool polarity);

long s_i64_and(long a, long b, int switches, long income, bool predicate,
               bool polarity);
long s_i64_or(long a, long b, int switches, long income, bool predicate,
              bool polarity);
long s_i64_xor(long a, long b, int switches, long income, bool predicate,
               bool polarity);
long s_i64_not(long a, int switches, long income, bool predicate,
               bool polarity);
long s_i64_mov(long a, int switches, long income, bool predicate,
               bool polarity);
ulong s_u64_mov(ulong a, int switches, ulong income, bool predicate,
                bool polarity);

// The long at addr: two 32-bit loads, low word first. The first load steps
// the address by the increment in switches (SW_INC_1, _2, _4 or _8; SW_INC_4
// when there is none), and the second load reads there, as in Habana's
// library. Where the predicate is off, the income.
long s_i64_ld_g_b(__global void *addr, int switches, long income,
                  bool predicate, bool polarity);
ulong s_u64_ld_g_b(__global void *addr, int switches, ulong income,
                   bool predicate, bool polarity);

// Store value at addr: two 32-bit stores, low word first, where the predicate
// is on. The switches are not used.
void s_i64_st_g_emulate(__global void *addr, long value, int switches,
                        const bool predicate, const bool polarity);
void s_u64_st_g_emulate(__global void *addr, ulong value, int switches,
                        const bool predicate, const bool polarity);

#endif // TPC_INT64_H_INCLUDED
