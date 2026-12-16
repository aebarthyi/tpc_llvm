// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s \
// RUN:   --implicit-check-not=jmpr --implicit-check-not=3072

// DeepSeek V4's index_emit steps through a row 1536 elements at a time from
// worker * 64, below 512 or 2048. The index space offset is never negative,
// so the inner loop runs at most 2 times; the pipeliner gave it a kernel for 2
// iterations at a time (a LOOP stepping by 3072), a prologue and a check of
// the trip count, which cost more than the loop saved.

void main(tensor out, int limit, int blocks_mode) {
  const int5 begin = get_index_space_offset(),
             end = begin + get_index_space_size();
  const int width = blocks_mode ? 2048 : 512;
  const int64 lanes = (int64)V_LANE_ID_32;
  for (int request = begin[1]; request < end[1]; ++request)
    for (int worker = begin[0]; worker < end[0]; ++worker)
      for (int offset = worker * 64; offset < width; offset += 24 * 64) {
        int64 ids = v_i32_sel_less_i32_b(lanes + offset, limit,
                                         lanes + offset, -1);
        v_i32_st_tnsr((int5){offset, request}, out, ids);
      }
}

// CHECK: loop {{.*}}, 1, <
// CHECK: loop {{.*}}, 1, <
// CHECK: loop {{.*}}, 1536, <
// CHECK-NOT: loop
