// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O1 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s

// s_u32_popcnt / s_u16_popcnt with SW_COUNT_ONES, the 8-bit count used as an
// int: from -O1 on, instcombine makes i32 and i16 llvm.ctpop of them, which
// could not be selected ("Cannot select: i32 = ctpop", Gaudium's
// qsa_gather_gaudi2.c).

// CHECK-DAG: popcnt.{{[iu]}}32 set=1
// CHECK-DAG: popcnt.{{[iu]}}16 set=1
// CHECK-DAG: popcnt.{{[iu]}}8 set=1

void main(tensor in, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  unsigned x = s_u32_ld_g(gen_addr(c, in));
  unsigned short h = (unsigned short)x;
  unsigned char b = (unsigned char)(x >> 8);
  int pc = (int)s_u32_popcnt(x, SW_COUNT_ONES) +
           (int)s_u16_popcnt(h, SW_COUNT_ONES) * 64 +
           (int)s_u8_popcnt(b, SW_COUNT_ONES) * 4096;
  s_i32_st_g(gen_addr(c, out), pc);
}
