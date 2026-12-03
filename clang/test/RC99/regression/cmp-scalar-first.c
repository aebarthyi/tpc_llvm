// RUN: %clang_cc1 -triple=tpc -emit-llvm -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck --check-prefix=ASM %s

// A vector comparison whose first operand is a scalar: the instruction takes
// the scalar second, so the operands change places and the comparison is
// mirrored, as in Habana's compiler. The fork swapped only the operands:
// v_f32_cmp_less_b(2.0f, x) was x < 2.

void main(tensor in, tensor out) {
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);
  int64 y = v_i32_ld_tnsr_b(c, in);

  x = v_f32_add_vb(x, 1.0f, 0, x, v_f32_cmp_less_b(2.0f, x), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.grt.v256i1.v64f32.f32.i1(<64 x float> {{.*}}, float 2.000000e+00,
  // ASM: cmp_grt.f32 {{.*}}, 0x40000000
  x = v_f32_add_vb(x, 1.0f, 0, x, v_f32_cmp_leq_b(2.0f, x), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.geq.v256i1.v64f32.f32.i1(<64 x float> {{.*}}, float 2.000000e+00,
  x = v_f32_add_vb(x, 1.0f, 0, x, v_f32_cmp_grt_b(2.0f, x), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.less.v256i1.v64f32.f32.i1(<64 x float> {{.*}}, float 2.000000e+00,
  x = v_f32_add_vb(x, 1.0f, 0, x, v_f32_cmp_geq_b(2.0f, x), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.leq.v256i1.v64f32.f32.i1(<64 x float> {{.*}}, float 2.000000e+00,
  x = v_f32_add_vb(x, 1.0f, 0, x, v_f32_cmp_eq_b(2.0f, x), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.eq.v256i1.v64f32.f32.i1(<64 x float> {{.*}}, float 2.000000e+00,
  y = v_i32_add_vb(y, 1, 0, y, v_i32_cmp_less_b(-1, y), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.grt.v256i1.v64i32.i32.i1(<64 x i32> {{.*}}, i32 -1,
  y = v_i32_add_vb(y, 1, 0, y, v_i32_cmp_less_b(y, -1), 0);
  // CHECK: call <256 x i1> @llvm.tpc.cmp.less.v256i1.v64i32.i32.i1(<64 x i32> {{.*}}, i32 -1,
  v_f32_st_tnsr(c, out, x);
  v_i32_st_tnsr(c, out, y);
}
