// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -DROWS=8 %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -DROWS=4 %s -o /dev/null 2>&1 | FileCheck --check-prefix=SHORT --allow-empty %s

// The loop over k runs ROWS times. Pipelined, an iteration takes 38 cycles
// (the interval, 2 stages), against 45 as it is, and the prologue and
// epilogue add about one interval. At 8 iterations that is 342 cycles
// against 360: pipelined. At 4, 190 against 180: left as it is
// (TPCPipelinerLoopInfo::shouldUseSchedule; the kernel
// deepseek_v41_expert_probe_read, 4 iterations of 35 against 40, took 5080
// cycles pipelined and takes 4152).

void main(tensor qweight, tensor scales, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  int5 sc = 0;
  int5 o = 0;
  for (int n = start[0] * 64; n < end[0] * 64; n += 64) {
    c[0] = sc[0] = o[0] = n;
    for (int g = start[1]; g < end[1]; g++) {
      sc[1] = g;
      const float64 scale = v_f32_ld_tnsr_b(sc, scales);
      for (int k = g * ROWS; k < g * ROWS + ROWS; k++) {
        c[1] = k;
        const int64 word = v_i32_ld_tnsr_b(c, qweight);
        for (int j = 0; j < 8; j++) {
          o[1] = k * 8 + j;
          const int64 nibble = ((word >> (4 * j)) & 15) - 8;
          v_f32_st_tnsr(o, out, convert_int64_to_float64(nibble, SW_RHNE) * scale);
        }
      }
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// SHORT-NOT: Pipelined
