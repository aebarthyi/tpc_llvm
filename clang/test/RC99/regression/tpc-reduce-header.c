// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-reduce.h, which tpc-special.h includes: whole-vector reductions.
// Every function is declared on gaudi2 and on no other target yet;
// tpc/difftest checks their results against Habana's compiler.

typedef __typeof__(v_bf16_reduce_nolut_add) t0;
typedef __typeof__(v_bf16_reduce_nolut_max) t1;
typedef __typeof__(v_bf16_reduce_nolut_min) t2;
typedef __typeof__(v_bf16_reduce_nolut_noshuffle_add) t3;
typedef __typeof__(v_bf16_reduce_nolut_noshuffle_max) t4;
typedef __typeof__(v_bf16_reduce_nolut_noshuffle_min) t5;
typedef __typeof__(v_bf16_reduce_to_f32_nolut_add) t6;
typedef __typeof__(v_f16_reduce_nolut_add) t7;
typedef __typeof__(v_f16_reduce_nolut_max) t8;
typedef __typeof__(v_f16_reduce_nolut_min) t9;
typedef __typeof__(v_f16_reduce_nolut_noshuffle_add) t10;
typedef __typeof__(v_f16_reduce_nolut_noshuffle_max) t11;
typedef __typeof__(v_f16_reduce_nolut_noshuffle_min) t12;
typedef __typeof__(v_f32_reduce_nolut_add) t13;
typedef __typeof__(v_f32_reduce_nolut_max) t14;
typedef __typeof__(v_f32_reduce_nolut_min) t15;
typedef __typeof__(v_f32_reduce_nolut_mul) t16;
typedef __typeof__(v_f32_reduce_nolut_noshuffle_add) t17;
typedef __typeof__(v_f32_reduce_nolut_noshuffle_max) t18;
typedef __typeof__(v_f32_reduce_nolut_noshuffle_min) t19;
typedef __typeof__(v_f32_reduce_nolut_noshuffle_mul) t20;
typedef __typeof__(v_f32_reduce_x2_add) t21;
typedef __typeof__(v_f32_reduce_x2_nolut_add) t22;
typedef __typeof__(v_f8_reduce_max) t23;
typedef __typeof__(v_f8_reduce_min) t24;
typedef __typeof__(v_f8_reduce_nolut_max) t25;
typedef __typeof__(v_f8_reduce_nolut_min) t26;
typedef __typeof__(v_h8_reduce_max) t27;
typedef __typeof__(v_h8_reduce_min) t28;
typedef __typeof__(v_h8_reduce_nolut_max) t29;
typedef __typeof__(v_h8_reduce_nolut_min) t30;
typedef __typeof__(v_i16_reduce_add) t31;
typedef __typeof__(v_i16_reduce_nolut_add) t32;
typedef __typeof__(v_i16_reduce_nolut_max) t33;
typedef __typeof__(v_i16_reduce_nolut_min) t34;
typedef __typeof__(v_i16_reduce_nolut_noshuffle_add) t35;
typedef __typeof__(v_i16_reduce_nolut_noshuffle_max) t36;
typedef __typeof__(v_i16_reduce_nolut_noshuffle_min) t37;
typedef __typeof__(v_i32_reduce_add_sat) t38;
typedef __typeof__(v_i32_reduce_nolut_add) t39;
typedef __typeof__(v_i32_reduce_nolut_max) t40;
typedef __typeof__(v_i32_reduce_nolut_min) t41;
typedef __typeof__(v_i32_reduce_nolut_noshuffle_add) t42;
typedef __typeof__(v_i32_reduce_nolut_noshuffle_max) t43;
typedef __typeof__(v_i32_reduce_nolut_noshuffle_min) t44;
typedef __typeof__(v_i8_reduce_nolut_max) t45;
typedef __typeof__(v_i8_reduce_nolut_min) t46;
typedef __typeof__(v_i8_reduce_nolut_noshuffle_max) t47;
typedef __typeof__(v_i8_reduce_nolut_noshuffle_min) t48;
typedef __typeof__(v_u16_reduce_nolut_add) t49;
typedef __typeof__(v_u16_reduce_nolut_noshuffle_add) t50;
typedef __typeof__(v_u32_reduce_nolut_add) t51;
typedef __typeof__(v_u32_reduce_nolut_noshuffle_add) t52;
typedef __typeof__(v_u8_reduce_nolut_max) t53;
typedef __typeof__(v_u8_reduce_nolut_min) t54;
typedef __typeof__(v_u8_reduce_nolut_noshuffle_max) t55;
typedef __typeof__(v_u8_reduce_nolut_noshuffle_min) t56;

void main() {}

// CHECK: error: use of undeclared identifier 'v_bf16_reduce_nolut_add'
