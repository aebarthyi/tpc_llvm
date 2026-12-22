// Loops whose exit test is not a plain compare of the counter with a value
// from before the loop: an invariant added to the counter (the second loop of
// ids: 1 + S + j < N), a counter that goes down by a value only known at run
// time (division by subtraction), and loops tested only at the bottom, whose
// body runs once whatever the boundary is.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64
// DIFFTEST: out i32 64 8
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 -3
// DIFFTEST: scalar i32 5
// DIFFTEST: scalar i32 23

static void put(tensor out, int row, int col, int v) {
  int5 o = {col, row, 0, 0, 0};
  s_i32_st_g(gen_addr(o, out), v);
}

// 1 + S + j < N: the compare reads j plus an invariant.
#define IDS(ROW, S, N)                                                         \
  for (int j = 0; 1 + (S) + j < (N); ++j) {                                    \
    int5 c = {(S) > 0 ? j % (S) : 0, 0, 0, 0, 0};                              \
    put(out, ROW, 1 + (S) + j, s_i32_ld_g(gen_addr(c, in)) + j);               \
  }

// while (r >= d): quotient and remainder are read after the loop.
#define DIV(ROW, COL, A, D)                                                    \
  {                                                                            \
    int r = (A), q = 0;                                                        \
    while (r >= (D)) { r -= (D); q++; }                                        \
    put(out, ROW, COL, q);                                                     \
    put(out, ROW, (COL) + 1, r);                                               \
  }

// The body runs at least once.
#define DODIV(ROW, COL, A, D)                                                  \
  {                                                                            \
    int r = (A), q = 0;                                                        \
    do { r -= (D); q++; } while (r >= (D));                                    \
    put(out, ROW, COL, q);                                                     \
    put(out, ROW, (COL) + 1, r);                                               \
  }
#define DOUP(ROW, COL, N)                                                      \
  {                                                                            \
    int i = 0;                                                                 \
    do { put(out, ROW, (COL) + i, i + 7); i++; } while (i < (N));              \
  }

void main(tensor in, tensor out, int zero, int neg, int five, int big) {
  for (int row = 0; row < 8; row++)
    for (int i = 0; i < 64; i++) put(out, row, i, -1);
  IDS(0, five, big)
  IDS(1, zero, five)
  IDS(2, big, five)
  DIV(3, 0, big, five)
  DIV(3, 2, five, big)
  DIV(3, 4, neg, five)
  DIV(3, 6, five, five)
  DODIV(3, 8, big, five)
  DODIV(3, 10, five, big)
  DODIV(3, 12, neg, five)
  DOUP(4, 0, big)
  DOUP(5, 0, zero)
  DOUP(6, 0, neg)
  DOUP(7, 0, five)
}
