// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-int64.h, which tpc-special.h includes: scalar long and ulong
// functions. Every function is declared on gaudi2 and on no other target
// yet; tpc/difftest checks their results against Habana's compiler. ulong
// is unsigned long on every target, as in Habana's compiler.

typedef __typeof__(s_i64_abs) t0;
typedef __typeof__(s_i64_add) t1;
typedef __typeof__(s_i64_and) t2;
typedef __typeof__(s_i64_cmp_eq) t3;
typedef __typeof__(s_i64_cmp_geq) t4;
typedef __typeof__(s_i64_cmp_grt) t5;
typedef __typeof__(s_i64_cmp_leq) t6;
typedef __typeof__(s_i64_cmp_less) t7;
typedef __typeof__(s_i64_cmp_neq) t8;
typedef __typeof__(s_i64_ld_g_b) t9;
typedef __typeof__(s_i64_max) t10;
typedef __typeof__(s_i64_min) t11;
typedef __typeof__(s_i64_mov) t12;
typedef __typeof__(s_i64_mul) t13;
typedef __typeof__(s_i64_not) t14;
typedef __typeof__(s_i64_or) t15;
typedef __typeof__(s_i64_st_g_emulate) t16;
typedef __typeof__(s_i64_sub) t17;
typedef __typeof__(s_i64_xor) t18;
typedef __typeof__(s_u64_add) t19;
typedef __typeof__(s_u64_cmp_eq) t20;
typedef __typeof__(s_u64_cmp_geq) t21;
typedef __typeof__(s_u64_cmp_grt) t22;
typedef __typeof__(s_u64_cmp_leq) t23;
typedef __typeof__(s_u64_cmp_less) t24;
typedef __typeof__(s_u64_cmp_neq) t25;
typedef __typeof__(s_u64_div) t26;
typedef __typeof__(s_u64_ld_g_b) t27;
typedef __typeof__(s_u64_max) t28;
typedef __typeof__(s_u64_min) t29;
typedef __typeof__(s_u64_mov) t30;
typedef __typeof__(s_u64_mul) t31;
typedef __typeof__(s_u64_st_g_emulate) t32;
typedef __typeof__(s_u64_sub) t33;
_Static_assert(sizeof(ulong) == 8 && (ulong)-1 > 0, "");

void main() {}

// CHECK: error: use of undeclared identifier 's_i64_abs'
// CHECK-NOT: ulong
