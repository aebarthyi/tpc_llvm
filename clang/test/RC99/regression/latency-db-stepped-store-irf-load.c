// Two operands had no entry in the latencies DB: they got the default latency
// (7) and the compiler printed "Consumer wasn't found in latencies DB" on
// stdout.
// - The address of a st_g that steps it was looked up as a scalar register,
//   so each st_g inc_4 waited 7 cycles for the previous one. The stepped
//   address takes the 1-cycle bypass, as it already did for a plain st_g, and
//   Habana's code stores back to back.
// - The income of an int5 ld_g was looked up as SRC_A. The lanes outside the
//   dimension mask keep the income, merged at the write as for SET_INDX: on the
//   gaudi2 and gaudi3 simulators they are right one cycle after the IRF ADD
//   that writes them.
//
// RUN: %tpc_clang -march=gaudi2 -O2 -no-instr-compress -mllvm -tpc-asm-format=3 -S %s -o %t2.s | count 0
// RUN: %python -c "import re, sys; L = open(sys.argv[1]).read().splitlines(); f = lambda p: next(i for i, l in enumerate(L) if re.search(p, l)); a = f(r'add\.i32\s+b11111 I'); s = f(r'st_g inc_4 AD\d+, S'); sys.exit(not (re.search(r'ld_g\s+b00010 I', L[a + 1]) and all('st_g inc_4' in L[s + k] for k in range(5))))" %t2.s
// RUN: %tpc_clang -march=gaudi3 -O2 -no-instr-compress -mllvm -tpc-asm-format=3 -S %s -o %t3.s | count 0
// RUN: %python -c "import re, sys; L = open(sys.argv[1]).read().splitlines(); f = lambda p: next(i for i, l in enumerate(L) if re.search(p, l)); a = f(r'add\.i32\s+b11111 I'); s = f(r'st_g inc_4 AD\d+, S'); sys.exit(not (re.search(r'ld_g\s+b00010 I', L[a + 1]) and all('st_g inc_4' in L[s + k] for k in range(5))))" %t3.s

void main(tensor in, tensor out, int a) {
  int5 c = {0, 0, 0, 0, 0};
  __global int *p = gen_addr(c, in);
  __global int *q = gen_addr(c, out);
  int5 i = {a, a + 1, a + 2, a + 3, a + 4};
  i = i + 100;
  int5 j = i_i32_ld_g(p, 0b00010, 0, i);
  s_i32_st_g_inc(&q, j[0]);
  s_i32_st_g_inc(&q, j[1]);
  s_i32_st_g_inc(&q, j[2]);
  s_i32_st_g_inc(&q, j[3]);
  s_i32_st_g_inc(&q, j[4]);
}
