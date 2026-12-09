// RUN: %tpc_clang -march=gaudi2 -O2 -no-instr-compress -S -mllvm -tpc-asm-format=2 -DPARTIAL %s -o - | FileCheck %s --check-prefix=ADDR
// RUN: %tpc_clang -march=gaudi2 -O2 -no-instr-compress -S -mllvm -tpc-asm-format=2 -DPLAIN %s -o - | FileCheck %s --check-prefix=ADDR
// RUN: %tpc_clang -march=gaudi2 -O2 -no-instr-compress -S -mllvm -tpc-asm-format=2 -DPRED %s -o - | FileCheck %s --check-prefix=PRED

// An LD_G with post-increment to a vector register reads its address and its
// predicate in the scalar pipe, where it steps the address, as an LD_G to a
// scalar does: it waits 7 cycles after GEN_ADDR (as in Habana's compiler) and
// 3 after the compare that sets its predicate. The vector latencies (1 and 2)
// let it start early; with 2 cycles from the compare the simulator loaded
// only some lanes.

void main(tensor f, tensor o, int k) {
  int5 c = 0;
  __global void *s = gen_addr(c, f);
  float64 a = v_f32_ld_tnsr_b(c, f);
#if defined(PARTIAL)
  float64 x = v_f32_ld_g_inc_partial_b(&s, 3, 1, 0, a, k > 3);
#elif defined(PLAIN)
  float64 x = v_f32_ld_g_inc_b(&s, 0, a, k > 3);
#else
  int q = k * k; q = q * k; q = q * k; q = q * k; q = q * k; q = q * k;
  float64 x = v_f32_ld_g_inc_b(&s, 0, a, q > 3);
#endif
  v_f32_st_tnsr(c, o, x);
}

// ADDR:      gen_addr dt=int8 [[AD:%AD[0-9]+]], 0x0, %I{{[0-9]+}}{{.*}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: {{.+}}
// ADDR-NEXT: ld_g inc_4 %V{{[0-9]+}}, [[AD]],

// PRED:      cmp_grt.i32  [[P:%SP[0-9]+]], %S{{[0-9]+}}, 0x3{{.*}}
// PRED-NEXT: {{.+}}
// PRED-NEXT: {{.+}}
// PRED-NEXT: ld_g inc_4 %V{{[0-9]+}}, %AD{{[0-9]+}}, [[P]]
