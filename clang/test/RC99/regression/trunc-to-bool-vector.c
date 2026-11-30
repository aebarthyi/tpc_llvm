// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// Instcombine turns (b & 1) * 5 into a select on `trunc <64 x i32> b to
// <64 x i1>`, which could not be selected ("Cannot select: v64i1 = truncate").
// A truncation to i1 lanes is the compare (b & 1) != 0.

void main(tensor in, tensor out) {
  int5 c = 0;
  uint64 b = v_u32_ld_tnsr_b(c, in);
  v_u32_st_tnsr(c, out, (b & 1U) * 5U);
}

// CHECK: and.{{[iu]}}32 [[B:%V[0-9]+]], %V{{[0-9]+}}, 0x1
// CHECK: sel_neq.{{[iu]}}32 %V{{[0-9]+}}, [[B]], 0x0
