// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-math-exp.h, which tpc-special.h includes: exponential, logarithm and power functions.
// Every function is declared on gaudi2 and on no other target yet;
// tpc/difftest checks their results against Habana's compiler.

typedef __typeof__(exp_approximated_4th_order_bf16) t0;
typedef __typeof__(exp_bf16) t1;
typedef __typeof__(exp_cephes_f16) t2;
typedef __typeof__(exp_cephes_f32) t3;
typedef __typeof__(exp_cephes_fast_f32) t4;
typedef __typeof__(exp_dn_clamp_f16) t5;
typedef __typeof__(exp_f16) t6;
typedef __typeof__(exp_f32) t7;
typedef __typeof__(exp_fast_nolut) t8;
typedef __typeof__(fast_exp_dn_clamp_bf16) t9;
typedef __typeof__(fast_exp_dn_clamp_f32) t10;
typedef __typeof__(fast_exp_hf8) t11;
typedef __typeof__(fast_exp_no_implicit_scale_hf8) t12;
typedef __typeof__(fast_pow2_bf16) t13;
typedef __typeof__(log1p_bf16) t14;
typedef __typeof__(log2_bf16) t15;
typedef __typeof__(log2_cephes_bf16) t16;
typedef __typeof__(log2_cephes_f16) t17;
typedef __typeof__(log_bf16) t18;
typedef __typeof__(log_f16) t19;
typedef __typeof__(log_f32) t20;
typedef __typeof__(pow2_bf16) t21;
typedef __typeof__(pow2_f16) t22;
typedef __typeof__(pow2_fast_f32) t23;
typedef __typeof__(pow_accurate_f16) t24;
typedef __typeof__(pow_bf16) t25;
typedef __typeof__(pow_f16) t26;
typedef __typeof__(pow_f32) t27;

void main() {}

// CHECK: error: use of undeclared identifier 'exp_approximated_4th_order_bf16'
