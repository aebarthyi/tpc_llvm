// Pipelined loops that run 0, less than 0, 3 and 9 times, each followed by code
// that only runs when the loop did: the loop's check for no iterations also
// guards that code, so it cannot be left to the hardware loop.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 8
// DIFFTEST: out f32 64 64 8 4
// DIFFTEST: out i32 8 2 4
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 -3
// DIFFTEST: scalar i32 3
// DIFFTEST: scalar i32 9

#define PART(K, N)                                                             \
  for (int t = 0; t < 8; t++) {                                                \
    int5 c = {0, t, 0, 0, 0}, e = {t, 0, K, 0, 0}, o = {0, 0, t, K, 0};        \
    float64 v = v_f32_ld_tnsr_b(c, in);                                        \
    int total = t;                                                             \
    if (N > 0) {                                                               \
      for (int j = 0; j < N; j++) {                                            \
        o[1] = list[j];                                                        \
        v_f32_st_tnsr(o, out, v);                                              \
      }                                                                        \
      total = N * 3 + t;                                                       \
      s_i32_st_g(gen_addr(e, ends), total);                                    \
    }                                                                          \
    e[1] = 1;                                                                  \
    s_i32_st_g(gen_addr(e, ends), total);                                      \
  }

void main(tensor in, tensor out, tensor ends, int n0, int n1, int n2, int n3) {
  int list[64];
#pragma loop_unroll(1)
  for (int j = 0; j < 64; j++) list[j] = (j * 7) & 63;
  PART(0, n0)
  PART(1, n1)
  PART(2, n2)
  PART(3, n3)
}
