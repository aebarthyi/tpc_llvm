// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-mx.h, which tpc-special.h includes: the OCP microscaling formats
// (e2m1fn, e8m0fnu, e4m3fn). Every function is declared on gaudi2 and on no
// other target yet; tpc/bench/kernels/mx checks their results against a
// Python reference of the formats, tpc/difftest/kernels/mx_types.c the packing.

typedef __typeof__(convert_e2m1fn_to_f32) t0;
typedef __typeof__(convert_e2m1fn_to_bf16) t1;
typedef __typeof__(convert_e4m3fn_to_f32) t2;
typedef __typeof__(convert_e4m3fn_to_bf16) t3;
typedef __typeof__(convert_e8m0fnu_to_f32) t4;
typedef __typeof__(convert_e8m0fnu_to_bf16) t5;
typedef __typeof__(convert_f32_to_e2m1fn) t6;
typedef __typeof__(convert_bf16_to_e2m1fn) t7;
typedef __typeof__(convert_f32_to_e4m3fn) t8;
typedef __typeof__(convert_bf16_to_e4m3fn) t9;
typedef __typeof__(mx_absmax32_f32) t10;
typedef __typeof__(mx_absmax32_bf16) t11;
typedef __typeof__(mx_scale_ceil_f32) t12;
typedef __typeof__(mx_scale_floor_f32) t13;
typedef __typeof__(mx_scale_ceil_bf16) t14;
typedef __typeof__(mx_scale_floor_bf16) t15;
typedef __typeof__(mx_scale_reciprocal_f32) t16;
typedef __typeof__(mx_scale_reciprocal_bf16) t17;
typedef __typeof__(mx_expand_scales32) t18;
typedef __typeof__(mx_absmax32x4_bf16) t19;
typedef __typeof__(mx_absmax128x2_bf16) t20;
typedef __typeof__(mx_spread_i16) t21;
typedef __typeof__(mx_spread_bf16) t22;
typedef __typeof__(mx_collect32x4_i16) t23;
typedef __typeof__(mx_order32x4_i16) t24;
typedef __typeof__(mx_expand_scales32_f32) t25;
typedef __typeof__(mx_expand_scales32_bf16) t26;
typedef __typeof__(mx_unpack_low_e2m1fn) t27;
typedef __typeof__(mx_unpack_high_e2m1fn) t28;
typedef __typeof__(mx_pack_e2m1fn) t29;

void main() {}

// CHECK: error: use of undeclared identifier 'convert_e2m1fn_to_f32'
