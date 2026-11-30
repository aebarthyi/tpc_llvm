// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// SW_CLIP_FP on a convert builtin: the front end asserted (emit_CONVERT_TO took
// only rounding modes and SW_LINEAR). Habana's compiler emits clip_fp.

void main(tensor in, tensor out) {
  int5 c = 0;
  bfloat256 x;
  x.v1 = v_bf16_ld_tnsr_b(c, in);
  c[1] = 1;
  x.v2 = v_bf16_ld_tnsr_b(c, in);
  c[1] = 0;
  v_h8_st_tnsr(c, out, convert_bfloat256_to_minihalf256(x, SW_RHNE | SW_CLIP_FP));
}

// CHECK: convert.bf16 all_lanes target_type=f8_152 rhne clip_fp
