// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s --check-prefixes=CHECK,GRECO,GAUDI2,GAUDI2-ONLY
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK,GRECO,GAUDI2,GAUDI2-ONLY
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK,GRECO,GAUDI2,GAUDI3
// RUN: %tpc_clang -march=greco -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK,GRECO,GRECO-ONLY
// RUN: %tpc_clang -march=gaudi -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK

// Builtins and forms of GitHub issue #7 that Habana's compiler builds and the
// fork rejected or crashed on (the simulator checks are in tpc/difftest:
// ld_g_inc_vector, ld_st_g_64, carry_gen_u32, ld_tnsr_partial_mod,
// lookup_2c_8bit, noinline_function and int5_variable_index).

#pragma tpc_printf (enable)

// noinline: the helper was left without a body ("used but not defined").
__attribute__((noinline)) int add1(int v) { return v + 1; }

void main(tensor in, tensor out, int k, int m, unsigned lo, unsigned hi) {
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);
  float64 a = x;
#ifdef __greco_plus__
  __global void *p = gen_addr(c, in);
  a = v_f32_ld_g_inc_b(&p, SW_INC_8, x, k > 3);
#ifdef __gaudi2_plus__
  float64 b = v_f32_ld_g_inc_vb(&p, 0, x, v_f32_cmp_grt_b(x, 0.0f), 0);
#else
  float64 b = v_f32_ld_g_inc_b(&p);
#endif
  float64 r = v_f32_ld_tnsr_partial_mod_b(c, in, m, 0, b);
#ifdef __gaudi2_plus__
  r = v_f32_ld_tnsr_partial_direct_mod_b(lo, hi, m, 0, r);
#endif
  uchar256 i8 = v_u8_ld_tnsr_b(c, in);
  uchar512 l = v_u8_lookup_2c(i8, 0, 0, (uchar512){0});
  v_u8_st_tnsr(c, out, l.v1 + l.v2);
  a += r;
#endif
  uint64 u = v_u32_carry_gen_b((uint64)x, (uint64)a);
  c[0] = add1(k);
  v_f32_st_tnsr(c, out, a + (float64)u);
  printf("k %d\n", k);
#ifdef __gaudi2_plus__
  __global int *q = (__global int *)gen_addr(c, in);
  long s = s_i64_ld_g_inc(&q) + s_i64_ld_g(q);
  s_u64_st_g(q, s);
  printf("s %ld\n", s);
#endif
}

// GRECO-DAG:       ld_g inc_8 %V{{[0-9]+}}, [[AD:%AD[0-9]+]], %SP{{[0-9]+}}
// GAUDI2-DAG:      ld_g inc_4 %V{{[0-9]+}}, [[AD]], %VP{{[0-9]+}}
// GRECO-ONLY-DAG:  ld_g inc_4 %V{{[0-9]+}}, [[AD]]
// GRECO-DAG:       mov  %LD_PARTIAL_REG, %S{{[0-9]+}}
// GRECO-DAG:       ld_tnsr partial %V{{[0-9]+}}, 0x0, %I{{[0-9]+}}, %LD_PARTIAL_REG
// GAUDI2-DAG:      ld_tnsr partial direct %V{{[0-9]+}}, %S{{[0-9]+}}, %S{{[0-9]+}}, %LD_PARTIAL_REG
// GRECO-ONLY-DAG:  lookup_2c   BV8_0 [[D:%D[0-9]+]], [[X:%V[0-9]+]], 0x0
// GRECO-ONLY-DAG:  lookup_2c   BV8_1 [[D]], [[X]], 0x0
// GAUDI2-ONLY-DAG: lookup_2c   BV8_0 [[D:%D[0-9]+]], [[X:%V[0-9]+]], 0x0
// GAUDI2-ONLY-DAG: lookup_2c   BV8_1 [[D]], [[X]], 0x0
// GAUDI3-DAG:      lookup_2c   BV8_0 part1 [[D:%D[0-9]+]], [[X:%V[0-9]+]], 0x0
// GAUDI3-DAG:      lookup_2c   BV8_0 part2 [[D]], [[X]], 0x0
// GAUDI3-DAG:      lookup_2c   BV8_1 part1 [[D]], [[X]], 0x0
// GAUDI3-DAG:      lookup_2c   BV8_1 part2 [[D]], [[X]], 0x0
// CHECK-DAG:       add.u32  [[S:%V[0-9]+]], %V{{[0-9]+}}, %V{{[0-9]+}}
// CHECK-DAG:       add.u32 carry %V{{[0-9]+}}, %V{{[0-9]+}}, 0x0
// GAUDI2-DAG:      ld_g inc_4 %S{{[0-9]+}}, [[Q:%AD[0-9]+]]
// GAUDI2-DAG:      ld_g inc_4 %S{{[0-9]+}}, [[Q]]
// GAUDI2-DAG:      st_g inc_4 [[ST:%AD[0-9]+]], %S{{[0-9]+}}
// GAUDI2-DAG:      st_g  [[ST]], %S{{[0-9]+}}
// CHECK-NOT:       call
