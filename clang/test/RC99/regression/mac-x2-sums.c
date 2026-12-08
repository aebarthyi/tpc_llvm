// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DSIDE_BY_SIDE %s -o - | FileCheck --check-prefix=PAIRS %s

// Each sum takes both halves of x, one MAC after the other. A MAC on the second
// half for one sum was paired with one on the first half for the next sum: each
// pair then waited for the one before it, and the sums changed halves, with
// copies. Sums that take one half each are paired.

void main(tensor a, tensor w, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  float64 s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
  for (int k = start[0] * 128; k < end[0] * 128; k += 128) {
    int5 c = {k, 0, 0, 0, 0}, d = {k + 64, 0, 0, 0, 0};
    const float128 x =
        convert_bfloat128_to_float128(v_bf16_ld_tnsr_b(c, a), SW_LINEAR);
#ifdef SIDE_BY_SIDE
#define SUM(A, B, W0, W1)                                                      \
  A = v_f32_mac_b(x.v1, W0, A);                                                \
  B = v_f32_mac_b(x.v2, W1, B);
#define SUMS                                                                   \
  SUM(s0, s1, w0, w1)                                                          \
  SUM(s2, s3, w2, w3)
#else
#define SUM(A, W0, W1)                                                         \
  A = v_f32_mac_b(x.v1, W0, A);                                                \
  A = v_f32_mac_b(x.v2, W1, A);
#define SUMS                                                                   \
  SUM(s0, w0, w1)                                                              \
  SUM(s1, w2, w3)                                                              \
  SUM(s2, w1, w2)                                                              \
  SUM(s3, w3, w0)
#endif
    const float64 w0 = v_f32_ld_tnsr_b(c, w), w1 = v_f32_ld_tnsr_b(d, w);
    c[1] = d[1] = 1;
    const float64 w2 = v_f32_ld_tnsr_b(c, w), w3 = v_f32_ld_tnsr_b(d, w);
    SUMS
  }
  int5 o = {0, start[0], 0, 0, 0};
  v_f32_st_tnsr(o, out, s0);
  o[0] = 64;
  v_f32_st_tnsr(o, out, s1);
  o[0] = 128;
  v_f32_st_tnsr(o, out, s2);
  o[0] = 192;
  v_f32_st_tnsr(o, out, s3);
}

// CHECK:     mac.f32
// CHECK-NOT: mac.f32 x2
// CHECK:     halt

// PAIRS:     mac.f32 x2
// PAIRS:     halt
