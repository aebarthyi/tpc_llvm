// v_u32_carry_gen_b (GitHub issue #7), which the fork lacked: the carry of
// a + b in each lane, an ADD then an ADD with CARRY of zeros, as in Habana's
// compiler, which emits both without a predicate whatever the arguments.
//  - out row 0: carry of a + b; row 1: carry of a + a (the top bit of a);
//    row 2: carry of a + b with a false predicate and an income (Habana
//    ignores them).
//
// DIFFTEST: arch gaudi gaudi2
// DIFFTEST: in  u32 64
// DIFFTEST: in  u32 64
// DIFFTEST: out u32 64 3
// DIFFTEST: scalar i32 2
// DIFFTEST: index-space 1 1 1

void main(tensor ta, tensor tb, tensor o, int k) {
  int5 c = 0;
  uint64 a = v_u32_ld_tnsr_b(c, ta);
  uint64 b = v_u32_ld_tnsr_b(c, tb);
  v_u32_st_tnsr(c, o, v_u32_carry_gen_b(a, b));
  c[1] = 1;
  v_u32_st_tnsr(c, o, v_u32_carry_gen_b(a, a));
  c[1] = 2;
  v_u32_st_tnsr(c, o, v_u32_carry_gen_b(a, b, 0, b, k > 3, 0));
}
