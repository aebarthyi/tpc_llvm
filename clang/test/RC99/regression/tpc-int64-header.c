// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only -ferror-limit=0 %s 2>&1 | FileCheck %s

// tpc-int64.h, which tpc-special.h includes: long and ulong functions,
// scalar and on vectors of 32 longs. Every function is declared on gaudi2 and
// on no other target yet; tpc/difftest checks their results against Habana's
// compiler. ulong, ll32, ull32, ulong32 and bool32 are defined on every
// target, as in Habana's compiler: a vector of 32 longs and its predicate
// fill one vector register and one predicate register.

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
typedef __typeof__(v_i64_abs_b) v0;
typedef __typeof__(v_i64_add_b) v1;
typedef __typeof__(v_i64_add_vb) v2;
typedef __typeof__(v_i64_and_vb) v3;
typedef __typeof__(v_i64_ld_g_b) v4;
typedef __typeof__(v_i64_ld_tnsr_b) v5;
typedef __typeof__(v_i64_ld_tnsr_partial_b) v6;
typedef __typeof__(v_i64_ld_tnsr_partial_vb) v7;
typedef __typeof__(v_i64_ld_tnsr_vb) v8;
typedef __typeof__(v_i64_mul_b) v9;
typedef __typeof__(v_i64_mul_round_b) v10;
typedef __typeof__(v_i64_mul_vb) v11;
typedef __typeof__(v_i64_neg_b) v12;
typedef __typeof__(v_i64_not_vb) v13;
typedef __typeof__(v_i64_or_vb) v14;
typedef __typeof__(v_i64_st_tnsr) v15;
typedef __typeof__(v_i64_xor_vb) v16;
typedef __typeof__(v_u64_add_b) v17;
typedef __typeof__(v_u64_add_vb) v18;
typedef __typeof__(v_u64_and_vb) v19;
typedef __typeof__(v_u64_const_b) v20;
typedef __typeof__(v_u64_eq_b) v21;
typedef __typeof__(v_u64_eq_vb) v22;
typedef __typeof__(v_u64_geq_b) v23;
typedef __typeof__(v_u64_geq_vb) v24;
typedef __typeof__(v_u64_grt_b) v25;
typedef __typeof__(v_u64_grt_vb) v26;
typedef __typeof__(v_u64_ld_g_b) v27;
typedef __typeof__(v_u64_ld_tnsr_b) v28;
typedef __typeof__(v_u64_ld_tnsr_partial_b) v29;
typedef __typeof__(v_u64_ld_tnsr_partial_vb) v30;
typedef __typeof__(v_u64_ld_tnsr_vb) v31;
typedef __typeof__(v_u64_leq_b) v32;
typedef __typeof__(v_u64_leq_vb) v33;
typedef __typeof__(v_u64_less_b) v34;
typedef __typeof__(v_u64_less_vb) v35;
typedef __typeof__(v_u64_max_b) v36;
typedef __typeof__(v_u64_min_b) v37;
typedef __typeof__(v_u64_mul_b) v38;
typedef __typeof__(v_u64_mul_round_b) v39;
typedef __typeof__(v_u64_mul_vb) v40;
typedef __typeof__(v_u64_not_vb) v41;
typedef __typeof__(v_u64_or_vb) v42;
typedef __typeof__(v_u64_reduce_nolut_add) v43;
typedef __typeof__(v_u64_reduce_nolut_prod) v44;
typedef __typeof__(v_u64_sel_eq_u64_b) v45;
typedef __typeof__(v_u64_sel_geq_u64_b) v46;
typedef __typeof__(v_u64_sel_grt_u64_b) v47;
typedef __typeof__(v_u64_sel_leq_u64_b) v48;
typedef __typeof__(v_u64_sel_less_u64_b) v49;
typedef __typeof__(v_u64_shl_b) v50;
typedef __typeof__(v_u64_shl_vb) v51;
typedef __typeof__(v_u64_shr_b) v52;
typedef __typeof__(v_u64_shr_vb) v53;
typedef __typeof__(v_u64_st_tnsr) v54;
typedef __typeof__(v_u64_sub_b) v55;
typedef __typeof__(v_u64_sub_vb) v56;
typedef __typeof__(v_u64_xor_vb) v57;
_Static_assert(sizeof(ll32) == 32 * sizeof(long) && sizeof(ull32) == 256 && sizeof(ulong32) == 256, "");
_Static_assert(sizeof(bool32) == 4 && _Alignof(bool32) == 256, "");
typedef __typeof__(to_bool32((bool256){0})) b0;
typedef __typeof__(from_bool32((bool32){0})) b1;

void main() {}

// CHECK: error: use of undeclared identifier 's_i64_abs'
// CHECK: error: use of undeclared identifier 'v_i64_abs_b'
// CHECK-NOT: ulong
// CHECK-NOT: ll32
// CHECK-NOT: bool32
