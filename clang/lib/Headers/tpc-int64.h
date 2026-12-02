//===-- tpc-int64.h - 64-bit integer functions --------------------*- C -*-===//
//
// Functions on long and ulong values (8 bytes), scalar and in vectors of 32
// (ll32, ull32): arithmetic, compares, minimum and maximum, logic, shifts,
// and loads and stores. Included by tpc-special.h.
//
// Each function returns its result where predicate != polarity and income
// otherwise; a vector predicate (bool32) chooses for each element. As in
// Habana's library, the switches are not used, except by the scalar loads
// (the increment, see s_i64_ld_g_b).
//
// A vector of 32 longs is one vector register: element K is the low word in
// lane 2K and the high word in lane 2K + 1 of an int64. The vector functions
// work on those words with 32-bit vector instructions, as Habana's library
// does, and give its results, except where noted. A bool32 has the 8 bits
// of each element equal; a compare sets them so.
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

/////////////////////////////////// VECTORS ///////////////////////////////////

// a + b, a - b, -a, the low 64 bits.
ll32 v_i64_add_b(ll32 a, ll32 b, int switches, ll32 income, bool predicate,
                 bool polarity);
ll32 v_i64_add_vb(ll32 a, ll32 b, int switches, ll32 income,
                  bool32 predicate, bool polarity);
ull32 v_u64_add_b(ull32 a, ull32 b, int switches, ull32 income,
                  bool predicate, bool polarity);
ull32 v_u64_add_vb(ull32 a, ull32 b, int switches, ull32 income,
                   bool32 predicate, bool polarity);
// Habana's v_u64_sub_b returns income minus the borrow of a - b where the
// predicate is off; this one returns income.
ull32 v_u64_sub_b(ull32 a, ull32 b, int switches, ull32 income,
                  bool predicate, bool polarity);
ull32 v_u64_sub_vb(ull32 a, ull32 b, int switches, ull32 income,
                   bool32 predicate, bool polarity);
ll32 v_i64_neg_b(ll32 a, int switches, ll32 income, bool predicate,
                 bool polarity);
// |a|, of a long: INT64_MIN gives 2^63.
ull32 v_i64_abs_b(ull32 a, int switches, ull32 income, bool predicate,
                  bool polarity);

// a * b, the low 64 bits.
ll32 v_i64_mul_b(ll32 a, ll32 b, int switches, ll32 income, bool predicate,
                 bool polarity);
ll32 v_i64_mul_vb(ll32 a, ll32 b, int switches, ll32 income,
                  bool32 predicate, bool polarity);
ull32 v_u64_mul_b(ull32 a, ull32 b, int switches, ull32 income,
                  bool predicate, bool polarity);
ull32 v_u64_mul_vb(ull32 a, ull32 b, int switches, ull32 income,
                   bool32 predicate, bool polarity);
// The high 64 bits of the 128-bit product of a and b as unsigned numbers,
// and for v_i64_mul_round_b, bits 63 to 126 of it (as Habana's library: the
// product of the bits, also for negative numbers).
ll32 v_i64_mul_round_b(ll32 a, ll32 b, int switches, ll32 income,
                       bool predicate, bool polarity);
ull32 v_u64_mul_round_b(ull32 a, ull32 b, int switches, ull32 income,
                        bool predicate, bool polarity);

ull32 v_u64_min_b(ull32 a, ull32 b, int switches, ull32 income,
                  bool predicate, bool polarity);
ull32 v_u64_max_b(ull32 a, ull32 b, int switches, ull32 income,
                  bool predicate, bool polarity);

// Logic of the two words of each element.
ll32 v_i64_and_vb(ll32 a, ll32 b, int switches, ll32 income,
                  bool32 predicate, bool polarity);
ll32 v_i64_or_vb(ll32 a, ll32 b, int switches, ll32 income, bool32 predicate,
                 bool polarity);
ll32 v_i64_xor_vb(ll32 a, ll32 b, int switches, ll32 income,
                  bool32 predicate, bool polarity);
ll32 v_i64_not_vb(ll32 a, int switches, ll32 income, bool32 predicate,
                  bool polarity);
ull32 v_u64_and_vb(ull32 a, ull32 b, int switches, ull32 income,
                   bool32 predicate, bool polarity);
ull32 v_u64_or_vb(ull32 a, ull32 b, int switches, ull32 income,
                  bool32 predicate, bool polarity);
ull32 v_u64_xor_vb(ull32 a, ull32 b, int switches, ull32 income,
                   bool32 predicate, bool polarity);
ull32 v_u64_not_vb(ull32 a, int switches, ull32 income, bool32 predicate,
                   bool polarity);

// Logical shifts by amount modulo 64 (_b), or by the amount of each element
// (_vb), which is below 64. Habana's _vb shifts by 0 put the low word into
// the high word (left) or the high word into the low word (right); these
// return a.
ull32 v_u64_shl_b(ull32 a, unsigned int amount);
ull32 v_u64_shl_vb(ull32 a, ull32 amount);
ull32 v_u64_shr_b(ull32 a, unsigned int amount);
ull32 v_u64_shr_vb(ull32 a, ull32 amount);

// Unsigned compares; where the predicate is off, the income.
bool32 v_u64_eq_b(ull32 a, ull32 b, int switches, bool32 income,
                  bool predicate, bool polarity);
bool32 v_u64_eq_vb(ull32 a, ull32 b, int switches, bool32 income,
                   bool32 predicate, bool polarity);
bool32 v_u64_less_b(ull32 a, ull32 b, int switches, bool32 income,
                    bool predicate, bool polarity);
bool32 v_u64_less_vb(ull32 a, ull32 b, int switches, bool32 income,
                     bool32 predicate, bool polarity);
bool32 v_u64_leq_b(ull32 a, ull32 b, int switches, bool32 income,
                   bool predicate, bool polarity);
bool32 v_u64_leq_vb(ull32 a, ull32 b, int switches, bool32 income,
                    bool32 predicate, bool polarity);
bool32 v_u64_grt_b(ull32 a, ull32 b, int switches, bool32 income,
                   bool predicate, bool polarity);
bool32 v_u64_grt_vb(ull32 a, ull32 b, int switches, bool32 income,
                    bool32 predicate, bool polarity);
bool32 v_u64_geq_b(ull32 a, ull32 b, int switches, bool32 income,
                   bool predicate, bool polarity);
bool32 v_u64_geq_vb(ull32 a, ull32 b, int switches, bool32 income,
                    bool32 predicate, bool polarity);

// c where the unsigned compare of a and b holds, d where it does not.
ull32 v_u64_sel_eq_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, int switches,
                         ull32 income, bool predicate, bool polarity);
ull32 v_u64_sel_less_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, int switches,
                           ull32 income, bool predicate, bool polarity);
ull32 v_u64_sel_leq_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, int switches,
                          ull32 income, bool predicate, bool polarity);
ull32 v_u64_sel_grt_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, int switches,
                          ull32 income, bool predicate, bool polarity);
ull32 v_u64_sel_geq_u64_b(ull32 a, ull32 b, ull32 c, ull32 d, int switches,
                          ull32 income, bool predicate, bool polarity);

// Every element (high << 32) | low; a is not used.
ull32 v_u64_const_b(ull32 a, unsigned int high, unsigned int low);

// The sum and the product of the 32 elements, modulo 2^64, in every element.
ull32 v_u64_reduce_nolut_add(ull32 x);
ull32 v_u64_reduce_nolut_prod(ull32 x64);

// The 32 longs at ndx of a tensor of 32-bit elements, whose first dim counts
// words: ndx[0] is doubled. The _partial loads put the size + 1 longs at ndx
// into elements offset to offset + size; the other elements are the income.
// Where the predicate is off, the income.
ll32 v_i64_ld_tnsr_b(int5 ndx, const signed char tensor, int switches,
                     ll32 income, bool predicate, bool polarity);
ll32 v_i64_ld_tnsr_vb(int5 ndx, char tensor, int switches, ll32 income,
                      bool32 predicate, bool polarity);
ll32 v_i64_ld_tnsr_partial_b(int5 ndx, char tensor, char size, char offset,
                             int switches, ll32 income, bool predicate,
                             bool polarity);
ll32 v_i64_ld_tnsr_partial_vb(int5 ndx, char tensor, char size, char offset,
                              int switches, ll32 income, bool32 predicate,
                              bool polarity);
ull32 v_u64_ld_tnsr_b(int5 ndx, const signed char tensor, int switches,
                      ull32 income, bool predicate, bool polarity);
ull32 v_u64_ld_tnsr_vb(int5 ndx, char tensor, int switches, ull32 income,
                       bool32 predicate, bool polarity);
ull32 v_u64_ld_tnsr_partial_b(int5 ndx, char tensor, char size, char offset,
                              int switches, ull32 income, bool predicate,
                              bool polarity);
ull32 v_u64_ld_tnsr_partial_vb(int5 ndx, char tensor, char size,
                               char offset, int switches, ull32 income,
                               bool32 predicate, bool polarity);
void v_i64_st_tnsr(int5 ndx, const signed char tensor, ll32 value,
                   int switches, bool predicate, bool polarity);
void v_u64_st_tnsr(int5 ndx, const signed char tensor, ull32 value,
                   int switches, bool predicate, bool polarity);

// The long at addr in every element (two global loads of 32-bit words);
// where the predicate is off, the income.
ll32 v_i64_ld_g_b(__global void *addr, int switches, ll32 income,
                  bool predicate);
ull32 v_u64_ld_g_b(__global void *addr, int switches, ull32 income,
                   bool predicate);

#endif // TPC_INT64_H_INCLUDED
