// Four addresses (gen_addr results) live through the block of the copies,
// to the loop that uses them. The machine scheduler did not count them:
// it put the copies' six gen_addrs first, ten addresses for the eight
// address registers of gaudi2, and the fork failed ("too many addresses are
// live at once").
//
// DIFFTEST: arch gaudi2 gaudi3
// DIFFTEST: in  i32 3
// DIFFTEST: in  f32 1 4
// DIFFTEST: out i32 3
// DIFFTEST: out f32 1 4
// DIFFTEST: scalar i32 5
// DIFFTEST: index-space 1

#define EACH(F) F(0) F(1) F(2) F(3)
#define ADDR(J)                                                              \
  __global__ float *q##J = (__global__ float *)gen_addr((int5){0, J}, acc_out); \
  s_f32_st_g(q##J, s_f32_ld_g(gen_addr((int5){0, J}, acc_in)));
#define BUMP(J) s_f32_st_g(q##J, s_f32_ld_g(q##J) + 1.5f);

void main(tensor src, tensor acc_in, tensor dst, tensor acc_out, int n) {
  EACH(ADDR)
  if (n > 1) {
#pragma unroll
    for (int k = 0; k < 3; k++) {
      const int5 i = {k};
      s_i32_st_g(gen_addr(i, dst), s_i32_ld_g(gen_addr(i, src)) + k);
    }
  }
  for (int r = 0; r < n; r++) {
    EACH(BUMP)
  }
}
