// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-random.h, which tpc-special.h includes: random numbers and stochastic rounding.
// Every function is declared on gaudi2 and on no other target yet;
// tpc/difftest checks their results against Habana's compiler.

typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_16bits) t0;
typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_32bits) t1;
typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_8bits) t2;
typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_8bits_linear) t3;
typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_8bits_linear_with_clip) t4;
typedef __typeof__(convert_bfloat256_to_minihalf256_stochastic_8bits_with_clip) t5;
typedef __typeof__(gen_stage1_seed_v64f32) t6;
typedef __typeof__(init_philox2x32_v128i32) t7;
typedef __typeof__(philox_gen_seed_v64i32) t8;
typedef __typeof__(update_philox2x32_v128i32) t9;

void main() {}

// CHECK: error: use of undeclared identifier 'convert_bfloat256_to_minihalf256_stochastic_16bits'
