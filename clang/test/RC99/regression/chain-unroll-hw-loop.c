// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -unroll-runtime-shared-counter=false -mllvm -pipeliner-iterative-budget=0 %s -o - | FileCheck %s

// The IR unroller unrolls this loop, which carries the best score and its
// index, 4 times at run time. Its counter only counts (niter + 4 ==
// unroll_iter), and LSR folds it into the loop's own induction variable,
// which starts at 1: the unrolled loop then compares i + 3 with the trip
// count while i steps by 4. TPCHardwareLoops took only a compare of i or of
// i + 4, so the unrolled loop kept a compare and a jump on every iteration
// (1cat's dflash2_select_path_i64_f32 ran 1.42x slower than without the
// unroll). i + 3 == n is i + 4 == n + 1: the loop now becomes a LOOP with the
// boundary moved by 1, and so does its remainder loop. The pipeliner's
// iterative search, off here, would take the unrolled loop.

void main(tensor scores, tensor out, int n) {
  int5 c = {0, 0, 0, 0, 0};
  float best = s_f32_ld_g(gen_addr(c, scores));
  int best_index = 0;
  for (int i = 1; i < n; ++i) {
    c[0] = i;
    const float s = s_f32_ld_g(gen_addr(c, scores));
    if (s > best) {
      best = s;
      best_index = i;
    }
  }
  int5 o = {0, 0, 0, 0, 0};
  s_i32_st_g(gen_addr(o, out), best_index);
}

// CHECK-LABEL: main:
// CHECK: add.i32 [[BOUND:%S[0-9]+]], %S{{[0-9]+}}, 0x1
// CHECK: loop 1, [[BOUND]], 4, <, [[END:\.LBB0_[0-9]+]]
// CHECK: [[END]]:
// CHECK: loop %S{{[0-9]+}}, 0, -1, >
// CHECK: halt
