// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-math.h, which tpc-special.h includes: math functions without the v_ prefix.
// Every function is declared on gaudi2 and on no other target yet;
// tpc/difftest checks their results against Habana's compiler.
// Habana's compiler also declares reciprocal_quake1_bf16,
// reciprocal_quake2_bf16 and rsqrt_quake_bf32 without code; the fork does
// not declare them.

typedef __typeof__(ceil_bf16) t0;
typedef __typeof__(ceil_f16) t1;
typedef __typeof__(ceil_f32) t2;
typedef __typeof__(cos_bf16) t3;
typedef __typeof__(cos_f16) t4;
typedef __typeof__(cos_f32) t5;
typedef __typeof__(cos_fast_f16) t6;
typedef __typeof__(cosh_cephes_f16) t7;
typedef __typeof__(custom_fast_reciprocal_bf16) t8;
typedef __typeof__(custom_fast_reciprocal_f32) t9;
typedef __typeof__(div_bf16) t10;
typedef __typeof__(erf_f32) t11;
typedef __typeof__(gelu_f16) t12;
typedef __typeof__(mod_bf16) t13;
typedef __typeof__(mod_f32) t14;
typedef __typeof__(positive_reciprocal_accurate_f32) t15;
typedef __typeof__(positive_reciprocal_fast_f32) t16;
typedef __typeof__(reciprocal_bf16) t17;
typedef __typeof__(reciprocal_cephes_f32) t18;
typedef __typeof__(reciprocal_cephes_fast_f32) t19;
typedef __typeof__(reciprocal_f16) t20;
typedef __typeof__(reciprocal_f32) t21;
typedef __typeof__(rsqrt_bf16) t22;
typedef __typeof__(rsqrt_f16) t23;
typedef __typeof__(rsqrt_f32) t24;
typedef __typeof__(rsqrt_fast_f32) t25;
typedef __typeof__(rsqrt_quake_f32) t26;
typedef __typeof__(sigmoid_f16) t27;
typedef __typeof__(sin_bf16) t28;
typedef __typeof__(sin_f16) t29;
typedef __typeof__(sin_f32) t30;
typedef __typeof__(sin_fast_f16) t31;
typedef __typeof__(sin_fast_f32) t32;
typedef __typeof__(sinh_cephes_f16) t33;
typedef __typeof__(sqrt_bf16) t34;
typedef __typeof__(sqrt_f16) t35;
typedef __typeof__(sqrt_f32) t36;
typedef __typeof__(sqrt_quake_bf16) t37;
typedef __typeof__(tanh_bf16) t38;
typedef __typeof__(tanh_f16) t39;
typedef __typeof__(tanh_f32) t40;
typedef __typeof__(tanh_i16) t41;

void main() {}

// CHECK: error: use of undeclared identifier 'ceil_bf16'
