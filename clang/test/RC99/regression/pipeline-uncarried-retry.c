// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -debug-only=tpc-msched %s -o %t.on.s 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-msched-uncarry-coordinates=false %s -o %t.off.s
// RUN: sed -e '/tpc_compiler/,$d' %t.on.s > %t.on
// RUN: sed -e '/tpc_compiler/,$d' %t.off.s > %t.off
// RUN: diff %t.on %t.off
// REQUIRES: asserts

// The add loop misses its lower bound with the coordinate carried (interval
// 3 for 2), is scheduled again without carrying it, does no better, and is
// scheduled a third time with it carried: the code is the same as without
// uncarrying (TPCModuloScheduling.cpp, TPCPipelinerLoopInfo::retrySchedule).

void main(tensor a, tensor b, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int x = start[0] * 64; x < end[0] * 64; x += 64) {
    c[0] = x;
    for (int y = start[1] * 32; y < end[1] * 32; y++) {
      c[1] = y;
      const float64 va = v_f32_ld_tnsr_b(c, a);
      const float64 vb = v_f32_ld_tnsr_b(c, b);
      v_f32_st_tnsr(c, out, va + vb);
    }
  }
}

// CHECK: Scheduling %bb.{{[0-9]+}} again without carrying its coordinates
// CHECK: Scheduling %bb.{{[0-9]+}} again with its coordinates carried
