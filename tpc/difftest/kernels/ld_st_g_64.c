// s_i64_ld_g, s_u64_ld_g, s_i64_ld_g_inc, s_u64_ld_g_inc, s_i64_st_g,
// s_u64_st_g, s_i64_st_g_inc and s_u64_st_g_inc (GitHub issue #7), which the
// fork lacked: two 32-bit accesses, low word first, as Habana's compiler
// emits them on gaudi2.
//  - out words 0-1: the long at words 0-1 plus the same long loaded by the
//    _inc form; 2-3: the ulong at words 2-3 times 3 (stored by s_u64_st_g);
//    4-7: the ulong at words 4-5 xor the one at 2-3, and the long at 6-7 minus
//    1, stored by the _inc forms one after the other; 8-9: a predicated-off
//    load (its income, 0x123456789); 10-11: a predicated-off store (the
//    output's own words).
//
// Always -O2: at -O0, Habana's compiler loads the low word of s_i64_ld_g
// with inc_1 (and l0cs), so the high word comes from 1 byte after the low
// word; its -O2 code steps 4 bytes, as the fork does at every level (lit test
// RC99/regression/issue7-builtins.c).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 16
// DIFFTEST: out i32 16
// DIFFTEST: scalar i32 3
// DIFFTEST: index-space 1 1 1
// DIFFTEST: cflags -O2

void main(tensor in, tensor out, int k) {
  int5 c = 0;
  long a = s_i64_ld_g(gen_addr(c, in));
  __global int *q = (__global int *)gen_addr(c, in);
  long b = s_i64_ld_g_inc(&q);
  ulong d = s_u64_ld_g_inc(&q);
  ulong e = s_u64_ld_g_inc(&q);
  long f = s_i64_ld_g(q);
  c[0] = 8;
  long g = s_i64_ld_g(gen_addr(c, in), 0, 0x123456789L, k > 5);

  c[0] = 0;
  s_i64_st_g(gen_addr(c, out), a + b);
  c[0] = 2;
  s_u64_st_g(gen_addr(c, out), d * 3);
  c[0] = 4;
  __global int *w = (__global int *)gen_addr(c, out);
  s_u64_st_g_inc(&w, e ^ d);
  s_i64_st_g_inc(&w, f - 1);
  s_i64_st_g(w, g);
  c[0] = 10;
  s_u64_st_g(gen_addr(c, out), 77, 0, k > 5);
}
