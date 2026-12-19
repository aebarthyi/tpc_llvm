// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-scheduled-estimate=false %s -o /dev/null 2>&1 | FileCheck --check-prefix=BOUND --allow-empty %s

// The pipeliner keeps a schedule only when its interval beats the loop as it
// is. The estimate of the loop as it is was the longest chain and the
// busiest slot: 38 cycles here (the vector slot), a tie with the interval of
// 38, so the loop was left as it is, where it takes 46 bundles: each
// convert waits for its shift and mask. A list schedule of one iteration
// sees that (45 cycles), and the loop is pipelined: 76 bundles for 2
// iterations. The loop is the one of the bench kernel dequant_int4_f32.

void main(tensor qweight, tensor scales, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const int words = get_dim_size(qweight, 1);
  int5 c = 0;
  int5 sc = 0;
  int5 o = 0;
  for (int n = start[0] * 64; n < end[0] * 64; n += 64) {
    c[0] = sc[0] = o[0] = n;
    for (int k = 0; k < words; k++) {
      c[1] = k;
      sc[1] = k / 16;
      const int64 word = v_i32_ld_tnsr_b(c, qweight);
      const float64 scale = v_f32_ld_tnsr_b(sc, scales);
      for (int j = 0; j < 8; j++) {
        o[1] = k * 8 + j;
        const int64 nibble = ((word >> (4 * j)) & 15) - 8;
        v_f32_st_tnsr(o, out, convert_int64_to_float64(nibble, SW_RHNE) * scale);
      }
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// BOUND-NOT: Pipelined
