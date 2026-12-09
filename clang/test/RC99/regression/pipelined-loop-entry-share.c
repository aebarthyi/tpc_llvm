// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// The inner loop is pipelined, with the loop as it was for the iterations left
// (see pipelined-loop-entry.c). It starts at the worker's first vector: its
// start changes in the loop around it, and the workers past the width have
// nothing to do. Then the loop keeps its own check for no iterations, which
// leaves with one jump; merged into the check for the pipelined loop, it was a
// jump to the LOOP of the loop as it was and the LOOP's jump out of it.

// CHECK:      loop {{.*}}, 1, <
// CHECK:      cmp_geq.i32 [[NONE:%SP[0-9]+]], [[START:%S[0-9]+]], [[WIDTH:%S[0-9]+]]
// CHECK-NOT:  {{cmp_|jmpr|loop}}
// CHECK:      jmpr [[END:.LBB[0-9_]+]], [[NONE]]
// CHECK:      cmp_less.i32 [[FEW:%SP[0-9]+]], %S{{[0-9]+}}, [[WIDTH]]
// CHECK:      jmpr [[REST:.LBB[0-9_]+]], ![[FEW]]
// CHECK:      loop {{.*}}, 3072, <
// CHECK:      [[REST]]:
// CHECK-NOT:  {{jmpr|loop}}
// CHECK:      loop [[START]], [[WIDTH]], 1536, <, [[END]]
// CHECK:      [[END]]:
// CHECK:      halt

void main(tensor out, int width, int limit) {
  const int5 begin = get_index_space_offset(), end = begin + get_index_space_size();
  const int64 lanes = (int64)V_LANE_ID_32;
  for (int request = begin[1]; request < end[1]; ++request)
    for (int worker = begin[0]; worker < end[0]; ++worker)
      for (int offset = worker * 64; offset < width; offset += 24 * 64) {
        int64 ids = v_i32_sel_less_i32_b(lanes + offset, limit, lanes + offset, -1);
        v_i32_st_tnsr((int5){offset, request}, out, ids);
      }
}
