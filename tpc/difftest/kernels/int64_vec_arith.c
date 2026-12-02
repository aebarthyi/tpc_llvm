// The vector functions of tpc-int64.h on 32 longs: add, sub, mul, mul_round,
// min, max, and, or, xor, not and const (neg and abs: int64_vec_shift.c),
// on eight pairs of
// vectors: random words (R), small words (S, -2 to 2: carries, borrows,
// equal and all-ones words), the two mixed (M: small low words and random
// high words, N: the reverse), and a vector with itself. Each function also
// runs with the predicate off and inverted by the polarity; the _vb
// functions with a compare's predicate (8 equal bits per long) and a random
// one (any bits). Each result is one row (low word, high word of each long).
//  - rows 0-71: the _b functions on the eight pairs;
//  - rows 72-91: the _b functions with the predicate off and inverted;
//  - rows 92-139: the _vb functions with the two predicates and the
//    inverted polarity;
//  - rows 140-143: const.
// Habana's v_u64_sub_b returns income minus the borrow where the predicate
// is off (the fork returns income, see tpc/README.md), so that case has no
// borrow here: a - 0. Habana's compiler cannot keep an ll32 in memory (it
// crashes at -O0), so the values are uint64 and no loop runs over them; with
// neg and abs here, it makes a <32 x i64> xor it cannot select.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 4
// DIFFTEST: in  i32 64 4 range=-2,2
// DIFFTEST: in  u8 256
// DIFFTEST: out i32 64 144
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0x89abcdef
// DIFFTEST: scalar i32 0x01234567

#define ROW(v) (o[1] = row++, v_i32_st_tnsr(o, out, (int64)(v), 0, 1, 0))
#define U(x) ((ull32)(x))
#define L(x) ((ll32)(x))

#define B_FUNCS(A, B, INC, P, POL)                                    \
  ROW(v_i64_add_b(L(A), L(B), 0, L(INC), P, POL));                    \
  ROW(v_u64_add_b(U(A), U(B), 0, U(INC), P, POL));                    \
  ROW(v_u64_sub_b(U(A), U(B), 0, U(INC), P, POL));                    \
  ROW(v_i64_mul_b(L(A), L(B), 0, L(INC), P, POL));                    \
  ROW(v_u64_mul_b(U(A), U(B), 0, U(INC), P, POL));                    \
  ROW(v_i64_mul_round_b(L(A), L(B), 0, L(INC), P, POL));              \
  ROW(v_u64_mul_round_b(U(A), U(B), 0, U(INC), P, POL));              \
  ROW(v_u64_min_b(U(A), U(B), 0, U(INC), P, POL));                    \
  ROW(v_u64_max_b(U(A), U(B), 0, U(INC), P, POL))

#define VB_FUNCS(A, B, INC, PR, POL)                                  \
  ROW(v_i64_add_vb(L(A), L(B), 0, L(INC), PR, POL));                  \
  ROW(v_u64_add_vb(U(A), U(B), 0, U(INC), PR, POL));                  \
  ROW(v_u64_sub_vb(U(A), U(B), 0, U(INC), PR, POL));                  \
  ROW(v_i64_mul_vb(L(A), L(B), 0, L(INC), PR, POL));                  \
  ROW(v_u64_mul_vb(U(A), U(B), 0, U(INC), PR, POL));                  \
  ROW(v_i64_and_vb(L(A), L(B), 0, L(INC), PR, POL));                  \
  ROW(v_i64_or_vb(L(A), L(B), 0, L(INC), PR, POL));                   \
  ROW(v_i64_xor_vb(L(A), L(B), 0, L(INC), PR, POL));                  \
  ROW(v_i64_not_vb(L(A), 0, L(INC), PR, POL));                        \
  ROW(v_u64_and_vb(U(A), U(B), 0, U(INC), PR, POL));                  \
  ROW(v_u64_or_vb(U(A), U(B), 0, U(INC), PR, POL));                   \
  ROW(v_u64_xor_vb(U(A), U(B), 0, U(INC), PR, POL))

void main(tensor rnd, tensor small, tensor bits, tensor out, int on_arg,
          int off_arg, unsigned k_hi, unsigned k_lo) {
  const bool on = on_arg, off = off_arg;
  int5 c = 0, o = 0;
  int row = 0;
  const bool64 odd = v_u32_cmp_eq_b(read_lane_id_4b_b() & 1, 1, 0, to_bool64((bool256){0}), 1, 0);

#define LOAD(i)                                                       \
  c[1] = i;                                                           \
  const uint64 r##i = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);            \
  const uint64 s##i = v_u32_ld_tnsr_b(c, small, 0, 0, 1, 0);          \
  const uint64 m##i = v_u32_mov_vb(r##i, 0, s##i, odd, 0);            \
  const uint64 n##i = v_u32_mov_vb(s##i, 0, r##i, odd, 0);
  LOAD(0) LOAD(1) LOAD(2) LOAD(3)

  B_FUNCS(r0, r1, s3, on, 0);
  B_FUNCS(s0, s1, r3, on, 0);
  B_FUNCS(m0, m1, n3, on, 0);
  B_FUNCS(n0, n1, m3, on, 0);
  B_FUNCS(r0, s2, m2, on, 0);
  B_FUNCS(m1, n2, r2, on, 0);
  B_FUNCS(s1, r3, n1, on, 0);
  B_FUNCS(n1, n1, s2, on, 0);

  // The predicate off, then inverted.
  for (int k = 0; k < 2; k++) {
    const bool pol = k;
    ROW(v_i64_add_b(L(m0), L(n1), 0, L(r2), off, pol));
    ROW(v_u64_add_b(U(m0), U(n1), 0, U(r2), off, pol));
    ROW(v_u64_sub_b(U(m0), U(0), 0, U(r2), off, pol));
    ROW(v_i64_mul_b(L(m0), L(n1), 0, L(r2), off, pol));
    ROW(v_u64_mul_b(U(m0), U(n1), 0, U(r2), off, pol));
    ROW(v_i64_mul_round_b(L(m0), L(n1), 0, L(r2), off, pol));
    ROW(v_u64_mul_round_b(U(m0), U(n1), 0, U(r2), off, pol));
    ROW(v_u64_min_b(U(m0), U(n1), 0, U(r2), off, pol));
    ROW(v_u64_max_b(U(m0), U(n1), 0, U(r2), off, pol));
    ROW(v_i64_add_b(L(r0), L(r1), 0, L(s2), off, pol));
  }

  // The _vb functions: a compare's predicate, a random one, and each with
  // the polarity inverted.
  c[1] = 0;
  const bool256 rbits = v_u8_cmp_grt_b(v_u8_ld_tnsr_b(c, bits, 0, 0, 1, 0), 127, 0, (bool256){0}, 1, 0);
  const bool32 rnd_pred = to_bool32(rbits);
  const bool32 cmp_pred = v_u64_less_b(U(m0), U(m1), 0, to_bool32((bool256){0}), 1, 0);
  VB_FUNCS(m0, m1, r1, cmp_pred, 0);
  VB_FUNCS(r0, s0, r2, rnd_pred, 0);
  VB_FUNCS(m0, m1, r3, cmp_pred, 1);
  VB_FUNCS(r0, s0, s1, rnd_pred, 1);

  ROW(v_u64_const_b(U(r0), k_hi, k_lo));
  ROW(v_u64_const_b(U(r1), 0, 0xffffffff));
  ROW(v_u64_const_b(U(r2), k_lo, 0));
  ROW(v_u64_const_b(U(r3), 1, 1));
}
