// The vector functions of tpc-int64.h on 32 longs: neg, abs, the shifts and
// the reductions. Values: random words (R), small words (S, -2 to 2), the two
// mixed (M: small low words, random high words; N: the reverse), and
// INT64_MIN, -1, 0 and INT64_MAX in every element. Each result is one row
// (low word, high word of each long).
//  - rows 0-23: neg and abs of the 12 values;
//  - rows 24-27: neg and abs with the predicate off and inverted;
//  - rows 28-163: shl_b and shr_b of R by 0 to 63, 64, 65, 127 and
//    0xffffffff;
//  - rows 164-175: shl_vb and shr_vb of R, S, M, N, and 32 and 63 by
//    amounts of 1 to 63 (0 becomes 32: Habana's shift by 0 is wrong, see
//    tpc/README.md);
//  - rows 176-191: reduce_nolut_add and reduce_nolut_prod of eight values.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 4
// DIFFTEST: in  i32 64 2 range=-2,2
// DIFFTEST: out i32 64 192
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0x80000000

#define ROW(v) (o[1] = row++, v_i32_st_tnsr(o, out, (int64)(v), 0, 1, 0))
#define U(x) ((ull32)(x))
#define L(x) ((ll32)(x))
#define UNARY(A, INC)                                                 \
  ROW(v_i64_neg_b(L(A), 0, L(INC), on, 0));                           \
  ROW(v_i64_abs_b(U(A), 0, U(INC), on, 0));
#define VSHIFT(A, N)                                                  \
  ROW(v_u64_shl_vb(U(A), U(N)));                                      \
  ROW(v_u64_shr_vb(U(A), U(N)));
#define REDUCE(A)                                                     \
  ROW(v_u64_reduce_nolut_add(U(A)));                                  \
  ROW(v_u64_reduce_nolut_prod(U(A)));

void main(tensor rnd, tensor small, tensor out, int on_arg, int off_arg,
          unsigned sign) {
  const bool on = on_arg, off = off_arg;
  int5 c = 0, o = 0;
  int row = 0;
  const bool64 odd = v_u32_cmp_eq_b(read_lane_id_4b_b() & 1, 1, 0, to_bool64((bool256){0}), 1, 0);

  c[1] = 0;
  const uint64 r0 = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);
  const uint64 s0 = v_u32_ld_tnsr_b(c, small, 0, 0, 1, 0);
  c[1] = 1;
  const uint64 r1 = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);
  const uint64 s1 = v_u32_ld_tnsr_b(c, small, 0, 0, 1, 0);
  c[1] = 2;
  const uint64 r2 = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);
  c[1] = 3;
  const uint64 r3 = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);
  const uint64 m0 = v_u32_mov_vb(r0, 0, s0, odd, 0);
  const uint64 n0 = v_u32_mov_vb(s1, 0, r1, odd, 0);
  const uint64 kmin = (uint64)v_u64_const_b(U(r0), sign, 0);
  const uint64 kneg = (uint64)v_u64_const_b(U(r0), 0xffffffff, 0xffffffff);
  const uint64 kzero = (uint64)v_u64_const_b(U(r0), 0, 0);
  const uint64 kmax = (uint64)v_u64_const_b(U(r0), sign - 1, 0xffffffff);

  UNARY(r0, r1) UNARY(r1, r2) UNARY(r2, r3) UNARY(r3, r0)
  UNARY(s0, r0) UNARY(s1, r1) UNARY(m0, r2) UNARY(n0, r3)
  UNARY(kmin, r0) UNARY(kneg, r1) UNARY(kzero, r2) UNARY(kmax, r3)
  ROW(v_i64_neg_b(L(m0), 0, L(r1), off, 0));
  ROW(v_i64_abs_b(U(m0), 0, U(r1), off, 0));
  ROW(v_i64_neg_b(L(m0), 0, L(r1), off, 1));
  ROW(v_i64_abs_b(U(m0), 0, U(r1), off, 1));

  for (unsigned n = 0; n < 68; n++) {
    const unsigned k = n < 64 ? n : n == 64 ? 64 : n == 65 ? 65 : n == 66 ? 127 : 0xffffffff;
    ROW(v_u64_shl_b(U(r0), k));
    ROW(v_u64_shr_b(U(r0), k));
  }

  // Amounts of 1 to 63 in the low words, 0 in the high words.
  uint64 amount = v_u32_and_b(r3, 63, 0, 0, 1, 0);
  amount = v_u32_sel_eq_u32_b(amount, 0, 32, amount, 0, 0, 1, 0);
  amount = v_u32_mov_vb(0, 0, amount, odd, 0);
  VSHIFT(r1, amount) VSHIFT(s1, amount) VSHIFT(m0, amount) VSHIFT(n0, amount)
  VSHIFT(r2, v_u64_const_b(U(r0), 0, 32)) VSHIFT(r2, v_u64_const_b(U(r0), 0, 63))

  REDUCE(r0) REDUCE(s0) REDUCE(m0) REDUCE(n0)
  REDUCE(kmin) REDUCE(kneg) REDUCE(kmax) REDUCE(v_u32_and_b(s1, 3, 0, 0, 1, 0))
}
