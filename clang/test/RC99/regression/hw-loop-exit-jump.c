// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// The loop that zeroes a bad row ends with a jump to the outer loop's latch,
// and the other row loop sits between the two. A LOOP ends by running the
// instruction after its body, so TPCHardwareLoops took only a loop whose exit
// block comes right after it, and this one kept a compare and a taken jump on
// every iteration (1cat's expert_token_wide6: 240 taken jumps per TPC run
// against Habana's 3; silicon spends ~7 cycles on each). The exit jump now
// gets a block of its own after the loop, which becomes a LOOP.

void main(tensor in, tensor out, int n, int m, int bad) {
  int5 c = {0, 0, 0, 0, 0};
  for (int b = 0; b < n; ++b) {
    c[1] = b;
    if (b == bad) {
      for (int k = 0; k < m; ++k) {
        c[2] = k;
        v_f32_st_tnsr(c, out, 0.0f);
      }
      continue;
    }
    for (int k = 0; k < m; ++k) {
      c[2] = k;
      float64 x = v_f32_ld_tnsr_b(c, in);
      v_f32_st_tnsr(c, out, x * 2.0f);
    }
  }
}

// CHECK-LABEL: main:
// CHECK: loop 0, %S0, 1, <, [[OUTER:\.LBB0_[0-9]+]]
// CHECK: loop 0, %S1, 1, <, [[END:\.LBB0_[0-9]+]]
// CHECK-NOT: jmpr
// CHECK: st_tnsr
// CHECK-NOT: jmpr
// CHECK: [[END]]:
// CHECK-NEXT: jmpr [[LATCH:\.LBB0_[0-9]+]]
// CHECK: [[LATCH]]:
// CHECK: [[OUTER]]:
// CHECK: halt
