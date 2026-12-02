// The unsigned compares of tpc-int64.h on 32 longs (eq, less, leq, grt, geq;
// _b and _vb) and the selects on them, on eight pairs of vectors: random
// words (R), small words (S, -2 to 2: equal words), the two mixed (M: small
// low words and random high words, N: the reverse, so equal high words often
// leave the decision to the low words), and a vector with itself. A
// compare's result is stored as its 256 predicate bits, one byte each; a
// select's as its longs (low word, high word). The incomes of the compares
// are random predicate bits, and the _vb compares take a compare's predicate
// (8 equal bits per long) or a random one (any bits).
//  - rows 0-79: the five compares and five selects of each pair;
//  - rows 80-99: the same with the predicate off and inverted;
//  - rows 100-119: the five _vb compares with the two predicates and the
//    inverted polarity.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 4
// DIFFTEST: in  i32 64 4 range=-2,2
// DIFFTEST: in  u8 256 2
// DIFFTEST: out i32 64 120
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 0

#define ROW(v) (o[1] = row++, v_i32_st_tnsr(o, out, (int64)(v), 0, 1, 0))
#define BITS(m) ROW(v_u8_mov_vb(1, 0, 0, from_bool32(m), 0))
#define U(x) ((ull32)(x))

#define CMP_B(A, B, C, D, INC, P, POL)                                       \
  BITS(v_u64_eq_b(U(A), U(B), 0, INC, P, POL));                              \
  BITS(v_u64_less_b(U(A), U(B), 0, INC, P, POL));                            \
  BITS(v_u64_leq_b(U(A), U(B), 0, INC, P, POL));                             \
  BITS(v_u64_grt_b(U(A), U(B), 0, INC, P, POL));                             \
  BITS(v_u64_geq_b(U(A), U(B), 0, INC, P, POL));                             \
  ROW(v_u64_sel_eq_u64_b(U(A), U(B), U(C), U(D), 0, U(A), P, POL));          \
  ROW(v_u64_sel_less_u64_b(U(A), U(B), U(C), U(D), 0, U(A), P, POL));        \
  ROW(v_u64_sel_leq_u64_b(U(A), U(B), U(C), U(D), 0, U(A), P, POL));         \
  ROW(v_u64_sel_grt_u64_b(U(A), U(B), U(C), U(D), 0, U(A), P, POL));         \
  ROW(v_u64_sel_geq_u64_b(U(A), U(B), U(C), U(D), 0, U(A), P, POL))

#define CMP_VB(A, B, INC, PR, POL)                                           \
  BITS(v_u64_eq_vb(U(A), U(B), 0, INC, PR, POL));                            \
  BITS(v_u64_less_vb(U(A), U(B), 0, INC, PR, POL));                          \
  BITS(v_u64_leq_vb(U(A), U(B), 0, INC, PR, POL));                           \
  BITS(v_u64_grt_vb(U(A), U(B), 0, INC, PR, POL));                           \
  BITS(v_u64_geq_vb(U(A), U(B), 0, INC, PR, POL))

void main(tensor rnd, tensor small, tensor bits, tensor out, int on_arg,
          int off_arg) {
  const bool on = on_arg, off = off_arg;
  int5 c = 0, o = 0;
  int row = 0;
  const bool64 odd = v_u32_cmp_eq_b(read_lane_id_4b_b() & 1, 1, 0, to_bool64((bool256){0}), 1, 0);

#define LOAD(i)                                                              \
  c[1] = i;                                                                  \
  const uint64 r##i = v_u32_ld_tnsr_b(c, rnd, 0, 0, 1, 0);                   \
  const uint64 s##i = v_u32_ld_tnsr_b(c, small, 0, 0, 1, 0);                 \
  const uint64 m##i = v_u32_mov_vb(r##i, 0, s##i, odd, 0);                   \
  const uint64 n##i = v_u32_mov_vb(s##i, 0, r##i, odd, 0);
  LOAD(0) LOAD(1) LOAD(2) LOAD(3)
  c[1] = 0;
  const bool32 inc = to_bool32(v_u8_cmp_grt_b(v_u8_ld_tnsr_b(c, bits, 0, 0, 1, 0), 127, 0, (bool256){0}, 1, 0));
  c[1] = 1;
  const bool32 rnd_pred = to_bool32(v_u8_cmp_grt_b(v_u8_ld_tnsr_b(c, bits, 0, 0, 1, 0), 127, 0, (bool256){0}, 1, 0));

  CMP_B(r0, r1, s0, s1, inc, on, 0);
  CMP_B(s0, s1, r2, r3, inc, on, 0);
  CMP_B(m0, m1, n0, n1, inc, on, 0);
  CMP_B(n0, n1, m2, m3, inc, on, 0);
  CMP_B(r0, s2, m1, n2, inc, on, 0);
  CMP_B(m1, n2, r3, s3, inc, on, 0);
  CMP_B(s1, r3, n3, m0, inc, on, 0);
  CMP_B(n1, n1, r1, s1, inc, on, 0);

  CMP_B(n0, n1, r0, r1, inc, off, 0);
  CMP_B(n0, n1, r0, r1, inc, off, 1);

  const bool32 cmp_pred = v_u64_less_b(U(n2), U(n3), 0, inc, 1, 0);
  CMP_VB(n0, n1, inc, cmp_pred, 0);
  CMP_VB(m2, r1, inc, rnd_pred, 0);
  CMP_VB(n0, n1, inc, cmp_pred, 1);
  CMP_VB(m2, r1, inc, rnd_pred, 1);
}
