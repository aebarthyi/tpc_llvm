// RUN: %codegen -S -O0 -triple tpc-none-none -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s

// Without optimizations, clang computes with a vector that only holds the
// scalar in its first element, and splats the result:
//   %v = insertelement poison, %row
//   %r = fmuladd(%v, <1.5, poison, ...>, <1.5, poison, ...>)
//   %s = shufflevector %r, poison, zeroinitializer
// The selector preshaper splats the scalar first. It took the operands of every
// user of %v for vectors, too, and an intrinsic has others.

void main(tensor in, tensor out, int n) {
  int5 at = {0};
  const bfloat128 scale = (bf16)1.5f;
  for (int row = 0; row < n; ++row) {
    const bfloat128 rowscale = scale + scale * (bf16)row;
    at[1] = row;
    v_bf16_st_tnsr(at, out, v_bf16_min_b(v_bf16_ld_tnsr_b(at, in), rowscale));
  }
}

// CHECK-LABEL: main:
// CHECK: convert.i32 {{.*}}target_type=bf16 {{.*}}[[ROW:%S[0-9]+]], %S
// CHECK: mov.bf16 [[ROWS:%V[0-9]+]], [[ROW]]
// CHECK: mul.bf16 [[PROD:%V[0-9]+]], [[ROWS]], 0x3fc0
// CHECK: add.bf16 [[SCALE:%V[0-9]+]], [[PROD]], 0x3fc0
// CHECK: min.bf16 {{.*}}[[SCALE]]
