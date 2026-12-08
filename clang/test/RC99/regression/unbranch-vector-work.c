// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck --check-prefix=BRANCH %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DSHORT %s -o - | FileCheck --check-prefix=PRED %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -mllvm -tpc-unbranch-max-vector-arithmetic=64 | FileCheck --check-prefix=PRED %s

// One tile in four needs 24 more vector instructions. Predicated, every tile
// takes their time (deepseek_v41_mla_stream_finish); they stay behind a branch.
// A few are still predicated, which keeps the loop one block.

// BRANCH:   {{^}}main:
// BRANCH:   jmpr
// PRED:     {{^}}main:
// PRED-NOT: jmpr
// PRED:     st_tnsr {{.*}}%SP
// PRED-NOT: jmpr
// PRED:     halt

#define STEP v = v_f32_mul_b(v, a); v = v_f32_add_b(v, b);
#define STEP4 STEP STEP STEP STEP

void main(tensor in, tensor out, int n, float x, float y) {
  float64 a = x, b = y;
  for (int t = 0; t < n; t++) {
    int5 c = {0, t, 0, 0, 0};
    float64 v = v_f32_mul_b(v_f32_ld_tnsr_b(c, in), b);
    if ((t & 3) == 3) {
#ifdef SHORT
      STEP
#else
      STEP4 STEP4 STEP4
#endif
      v_f32_st_tnsr(c, out, v);
    } else {
      c[1] = t + n;
      v_f32_st_tnsr(c, out, v);
    }
  }
}
