// RUN: %clang_cc1 -triple=tpc -emit-llvm -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O1 -S %s -o - | FileCheck --check-prefix=ASM %s

// Builtins that took an operand from the wrong argument. Habana's compiler
// does the same, without a verifier: it puts the size in the RMW register of
// st_tnsr_partial_rmw_direct, and predicates s_convert_i64_to_i32 on its
// income, with its predicate as the polarity and its switches as the income.

void main(unsigned a1, unsigned a2, tensor in, int s0, int s1, int inc, int p) {
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);

  // rmw is the argument after the value, then size and offset. The fork read
  // the size as rmw, an i8 in an i32 operand, and asserted.
  v_f32_st_tnsr_partial_rmw_direct(a1, a2, x, 3, 8, 4);
  // CHECK: call void @llvm.tpc.st.tnsr.partial.rmw.direct.v64f32(i32 {{.*}}, i32 {{.*}}, <64 x float> {{.*}}, i32 3, i32 {{.*}}, i32 67,
  // ASM-DAG: mov.i32 [[RMW:%S[0-9]+]], 0x3
  // ASM-DAG: mov %ST_RMW_REG, [[RMW]]

  // income, predicate and polarity are arguments 3, 4 and 5.
  int r = s_convert_i64_to_i32(-1, s0, 0, inc, p > 3, 1);
  // CHECK: call i32 @llvm.tpc.convert.int64.i32.i32.i32.i1(i32 -1, i32 {{.*}}, i32 0, i32 [[INC:%.*]], i1 [[P:%.*]], i1 true)
  // ASM-DAG: convert.i64 {{.*}} !%SP
  r += s_convert_i64_to_i32(-1, s1, 0, inc, 0, 0);
  // CHECK: call i32 @llvm.tpc.convert.int64.i32.i32.i32.i1(i32 -1, i32 {{.*}}, i32 0, i32 {{.*}}, i1 false, i1 false)
  v_i32_st_tnsr(c, in, r);
}
