// Pipelined loops behind a guard that does not test their counter: the loop
// around does not change the guard, and the LOOP that runs the iterations left
// has it as its predicate. The guards hold or not, the loops run no, a few or
// many iterations, and the difference of the bounds of one wraps, so that it
// is positive where the loop must not run. The do-while runs at least once.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  bf16 5120 4
// DIFFTEST: out bf16 5120 4 8
// DIFFTEST: index-space 1 4
// DIFFTEST: scalar i32 3
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 2147483600
// DIFFTEST: scalar i32 -2147483600

static inline bfloat128 work(bfloat128 x, bfloat128 scale) {
  x = x * scale;
  x = (x - v_bf16_max_b(x, (bf16)0.25f) * (bf16)0.5f) * (bf16)3.0f;
  return v_bf16_min_b(x, scale) + x * (bf16)0.125f;
}

void main(tensor in, tensor out, int on, int off, int high, int low) {
  const int5 begin = get_index_space_offset();
  const int5 end = begin + get_index_space_size();
  const bfloat128 scale = (bf16)1.5f;
  for (int which = 0; which < 4; ++which) {
    // 0, 5, 18 and 40 iterations; the last runs the kernel several times.
    const int count = which == 0 ? 0 : which == 1 ? 5 : which == 2 ? 18 : 40;
    const int from = begin[1] + which, to = from + count;
    // The index space's bounds, compared as registers of indices.
    int5 b = {from, 0, 0, 0, 0}, e = {to, 0, 0, 0, 0};
    for (int row = begin[1]; row < end[1]; ++row) {
      const bfloat128 rowscale = scale + (bf16)row;
      for (int i = b[0]; i < e[0]; ++i) {
        int5 at = {(i - from) * 128, row, which, 0, 0};
        v_bf16_st_tnsr(at, out, work(v_bf16_ld_tnsr_b(at, in), rowscale));
      }
    }
  }
  // A flag, on and off.
  for (int row = begin[1]; row < end[1]; ++row) {
    const bfloat128 rowscale = scale - (bf16)row;
    if (on > 2)
      for (int i = 0; i < on * 7; ++i) {
        int5 at = {i * 128, row, 4, 0, 0};
        v_bf16_st_tnsr(at, out, work(v_bf16_ld_tnsr_b(at, in), rowscale));
      }
    if (off > 2)
      for (int i = 0; i < on * 7; ++i) {
        int5 at = {i * 128, row, 5, 0, 0};
        v_bf16_st_tnsr(at, out, work(v_bf16_ld_tnsr_b(at, in), rowscale));
      }
  }
  // low - high is 96, but the loop must not run.
  for (int row = begin[1]; row < end[1]; ++row) {
    const bfloat128 rowscale = scale * (bf16)row;
    for (int i = high; i < low; ++i) {
      int5 at = {(i - high) * 128, row, 6, 0, 0};
      v_bf16_st_tnsr(at, out, work(v_bf16_ld_tnsr_b(at, in), rowscale));
    }
  }
  // At least once, behind a flag.
  for (int row = begin[1]; row < end[1]; ++row) {
    const bfloat128 rowscale = scale + scale * (bf16)row;
    if (on > 2) {
      int i = 0;
      do {
        int5 at = {i * 128, row, 7, 0, 0};
        v_bf16_st_tnsr(at, out, work(v_bf16_ld_tnsr_b(at, in), rowscale));
        ++i;
      } while (i < off);
    }
  }
}
