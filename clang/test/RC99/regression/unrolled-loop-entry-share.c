// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// As in unrolled-loop-entry.c, but the inner loop starts at the row: its start
// changes from one iteration of the outer loop to the next, as for a share of
// the work, and it may run no iterations in some of them. Then the loop keeps
// its own check for none, which jumps past both loops: without it, the setup of
// the unrolled loop, the values passed between the loops, the check for none
// left and two LOOPs ran for nothing.

// CHECK:      add.i32 st [[BOUND:%S[0-9]+]], [[N:%S[0-9]+]], -0x3
// CHECK:      loop 0, %S{{[0-9]+}}, 1, <
// CHECK:      cmp_geq.i32 [[NONE:%SP[0-9]+]], %S32, [[N]]
// CHECK:      jmpr [[END:.LBB[0-9_]+]], [[NONE]]
// CHECK:      cmp_geq.i32 [[FEW:%SP[0-9]+]], %S32, [[BOUND]]
// CHECK:      jmpr [[REST:.LBB[0-9_]+]], [[FEW]]
// CHECK-NOT:  jmpr
// CHECK:      loop {{.*}}, [[BOUND]], 4, <
// CHECK-NOT:  jmpr
// CHECK:      [[REST]]:
// CHECK:      loop {{.*}}, [[N]], 1, <, [[END]]
// CHECK-NOT:  jmpr
// CHECK:      halt

void main(tensor in, tensor out, int rows, int n) {
  for (int t = 0; t < rows; t++) {
    int5 c = {0, t, 0, 0, 0}, d = {64, t, 0, 0, 0};
    float64 a = v_f32_ld_tnsr_b(c, in), b = v_f32_ld_tnsr_b(d, in);
    for (int j = t; j < n; j++) {
      c[2] = j;
      d[2] = j;
      a += v_f32_ld_tnsr_b(c, in);
      b += v_f32_ld_tnsr_b(d, in);
    }
    c[2] = 0;
    d[2] = 0;
    v_f32_st_tnsr(c, out, a);
    v_f32_st_tnsr(d, out, b);
  }
}
