// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O1 -S %s -o - | FileCheck %s

// Unsigned division by a constant whose magic number has 33 bits. LLVM widens
// it to a 64-bit multiply where i64 has one, and it took TPC's i64, the type of
// global addresses, for such a type ("Cannot select: i32 = truncate").

// CHECK-COUNT-3: mul.u32 upper32
void main(tensor in, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  unsigned x = s_u32_ld_g(gen_addr(c, in));
  s_u32_st_g(gen_addr(c, out), x / 7u);
  c[0] = 1;
  s_u32_st_g(gen_addr(c, out), x % 19u);
  c[0] = 2;
  s_u32_st_g(gen_addr(c, out), x / 4095u);
}
