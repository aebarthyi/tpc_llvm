// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -mllvm -tpc-msched-merge-checks=false | FileCheck --check-prefix=OFF %s

// The inner loop is pipelined. When it runs few iterations, the loop as it was
// runs them, and the way there was a jump for none, a check computed in the
// outer loop, a jump for few and, after the pipelined loop, one for none left.
// Now the check is computed before the outer loop and there is one jump: the
// LOOP instruction itself runs no iterations when there are none.

// CHECK-NOT: add.i32 {{.*}}, -0x4
// CHECK:     cmp_grt.i32 [[P:%SP[0-9]+]], %S{{[0-9]+}}, 0x4
// CHECK-NOT: cmp_
// CHECK:     loop 0, %S{{[0-9]+}}, 1, <
// CHECK-NOT: cmp_
// CHECK:     jmpr {{.*}}[[P]]
// CHECK:     loop {{.*}}, 1, -2, >
// CHECK-NOT: {{jmpr|cmp_}}
// CHECK:     loop {{.*}}, 0, -1, >
// CHECK-NOT: jmpr
// CHECK:     halt

// OFF:         loop 0, %S{{[0-9]+}}, 1, <
// OFF-COUNT-3: jmpr
// OFF:         halt

void main(tensor in, tensor out, int rows, int n) {
  int list[64];
#pragma loop_unroll(1)
  for (int j = 0; j < 64; j++) list[j] = (j * 7) & 63;
  for (int t = 0; t < rows; t++) {
    int5 c = {0, t, 0, 0, 0}, o = {0, 0, t, 0, 0};
    float64 v = v_f32_ld_tnsr_b(c, in);
    for (int j = 0; j < n; j++) {
      o[1] = list[j];
      v_f32_st_tnsr(o, out, v);
    }
  }
}
