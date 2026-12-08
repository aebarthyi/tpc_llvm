// RUN: %tpc_clang -march=gaudi2 -O2 -ffp-contract=off -S %s -o - | FileCheck %s

// Each step uses the value before it in two instructions, so 2^40 paths lead from the load to
// the linear conversion. TPCEliminateRedundantLinearity followed every one of
// them (deepseek_v41_fp4_norm_rope_publish took a minute to compile).

// CHECK: convert.bf16

#define STEP v = v + v * a;
#define STEP10 STEP STEP STEP STEP STEP STEP STEP STEP STEP STEP

void main(tensor in, tensor copy, tensor wide, bf16 s) {
  int5 c = {0, 0, 0, 0, 0};
  bfloat128 a = s;
  bfloat128 v = v_bf16_ld_tnsr_b(c, in);
  STEP10 STEP10 STEP10 STEP10
  v_bf16_st_tnsr(c, copy, v);
  float128 w = convert_bfloat128_to_float128(v, SW_LINEAR);
  v_f32_st_tnsr(c, wide, w.v1);
  c[0] = 64;
  v_f32_st_tnsr(c, wide, w.v2);
}
