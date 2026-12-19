// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass-analysis=pipeliner -mllvm -pipeliner-max-mii=27 %s -o /dev/null 2>&1 | FileCheck --check-prefix=LIMIT %s

// A row loop with 46 vector operations an iteration and a chain of 16
// multiplies. Its lower bound on the initiation interval is 46, above 27,
// the limit LLVM's MachinePipeliner takes for every target ("we don't
// pipeline large loops"). On TPC the limit is 128 (-tpc-msched-max-mii),
// unless -pipeliner-max-mii is given: a loop of a few dozen vector
// operations is common, and pipelining it pays. Here 139 bundles for 3
// iterations, against 99 bundles for one as it is.

#define P(k) const float64 p##k = v * (float)(k) + (float)(k) * 0.125f;

void main(tensor a, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int x = start[0] * 64; x < end[0] * 64; x += 64) {
    c[0] = x;
    for (int y = start[1] * 32; y < end[1] * 32; y++) {
      c[1] = y;
      const float64 v = v_f32_ld_tnsr_b(c, a);
      P(1) P(2) P(3) P(4) P(5) P(6) P(7) P(8)
      P(9) P(10) P(11) P(12) P(13) P(14) P(15) P(16)
      const float64 r = p1 * p2 * p3 * p4 * p5 * p6 * p7 * p8 * p9 * p10 * p11 * p12 * p13 * p14 * p15 * p16;
      v_f32_st_tnsr(c, out, r);
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// LIMIT: remark: Minimal Initiation Interval too large: 46 > 27.
// LIMIT-NOT: Pipelined
