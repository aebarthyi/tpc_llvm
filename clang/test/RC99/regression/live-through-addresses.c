// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// The four addresses p0..p3 live through the block of the copies, to the
// loop that uses them. The machine scheduler counted only the addresses a
// block uses: it put the copies' six gen_addrs first, ten addresses for the
// eight address registers of gaudi2, which cannot be spilled ("too many
// addresses are live at once"). It now counts the addresses live through
// the block too, and keeps a copy's addresses next to its ld_g and st_g.

#define EACH(F) F(0) F(1) F(2) F(3)
#define ADDR(J) \
  __global__ float *p##J = (__global__ float *)gen_addr((int5){0, J}, acc);
#define BUMP(J) s_f32_st_g(p##J, s_f32_ld_g(p##J) + 1.0f);

void main(tensor src, tensor dst, tensor acc, int n) {
  EACH(ADDR)
  if (n > 1) {
#pragma unroll
    for (int k = 0; k < 3; k++) {
      int5 i = {k, 0, 0, 0, 0};
      s_i32_st_g(gen_addr(i, dst), s_i32_ld_g(gen_addr(i, src)));
    }
  }
  for (int r = 0; r < n; r++) {
    EACH(BUMP)
  }
}

// CHECK: main:
// CHECK: halt
