// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -mllvm -unroll-runtime-shared-counter=false | FileCheck --check-prefix=OFF %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm %s -o - | FileCheck --check-prefix=IR %s

// The inner loop carries sums, so it is unrolled in order, with a loop for the
// iterations left. Both count with j, and a loop of few iterations is reached
// with one jump, on a check made before the outer loop; the LOOP instruction
// itself runs no iterations when there are none. With counters of their own
// there was a jump for no iterations, one for fewer than 4 and one for none
// left, and the trip count and its remainder were computed.

// CHECK:      add.i32 st [[BOUND:%S[0-9]+]], [[N:%S[0-9]+]], -0x3
// CHECK-NOT:  and.i32
// CHECK:      loop 0, %S{{[0-9]+}}, 1, <
// CHECK-NEXT: cmp_less.i32 [[FEW:%SP[0-9]+]], [[BOUND]], 0x2
// CHECK-NOT:  {{cmp_|jmpr}}
// CHECK:      jmpr [[REST:.LBB[0-9_]+]], [[FEW]]
// CHECK-NOT:  jmpr
// CHECK:      loop {{.*}}, [[BOUND]], 4, <
// CHECK-NOT:  jmpr
// CHECK:      [[REST]]:
// CHECK:      loop {{.*}}, [[N]], 1, <
// CHECK-NOT:  jmpr
// CHECK:      halt

// OFF:         and.i32
// OFF:         loop 0, %S{{[0-9]+}}, 1, <
// OFF-COUNT-3: jmpr
// OFF:         halt

// The bound saturates: for an n near the smallest int, n - 3 must not wrap.
// IR:     [[END:%.*]] = tail call i32 @llvm.sadd.sat.i32(i32 %n, i32 -3)
// IR:     icmp slt i32 [[END]], 2
// IR-NOT: {{niter|epil.iter|xtraiter}}

void main(tensor in, tensor out, int rows, int n) {
  for (int t = 0; t < rows; t++) {
    int5 c = {0, t, 0, 0, 0}, d = {64, t, 0, 0, 0};
    float64 a = v_f32_ld_tnsr_b(c, in), b = v_f32_ld_tnsr_b(d, in);
    for (int j = 1; j < n; j++) {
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
