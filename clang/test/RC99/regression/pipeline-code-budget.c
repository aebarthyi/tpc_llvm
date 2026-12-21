// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-code-budget=200 %s -o /dev/null 2>&1 | FileCheck --check-prefix=BUDGET %s

// The pipeliner takes a loop only while the function, the loops it already
// pipelined and this loop's prologue, epilogue and kernel copies included,
// stays within -tpc-msched-code-budget machine instructions
// (TPCPipelinerLoopInfo::shouldUseSchedule). Each loop here has 26 that
// become 104 pipelined (4 stages, 4 copies); the function has 57 before the
// first. With a budget of 200 the first loop it takes (the last one) fits,
// at 135, and the next, at 232, does not.
//
// On the card a kernel slows down sharply once its code passes the 64 KB
// instruction cache: gdn_state_commit_f32 with 17 pipelined loops had 84800
// bytes and took 777 us, 112 us before they were pipelined; at the default
// budget of 3000 it keeps 6 of them, 54048 bytes, 107 us.

#define LOOP(T)                                                                \
  for (int i = start[0]; i < end[0]; i++) {                                    \
    c[0] = i * 64;                                                             \
    const float64 x = v_f32_ld_tnsr_b(c, in);                                  \
    v_f32_st_tnsr(c, out##T, ((x * x + x) * x + 1.0f) * x + 2.0f);             \
  }

void main(tensor in, tensor out0, tensor out1, tensor out2) {
  const int5 start = get_index_space_offset() * 64;
  const int5 end = start + get_index_space_size() * 64;
  int5 c = 0;
  LOOP(0)
  LOOP(1)
  LOOP(2)
}

// CHECK-COUNT-3: remark: Pipelined succesfully!

// BUDGET:     pipeline-code-budget.c:[[@LINE-5]]:3: remark: Pipelined succesfully!
// BUDGET-NOT: Pipelined
