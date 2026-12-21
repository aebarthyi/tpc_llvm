// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-asm-format=3 %s -o - | FileCheck %s

// The packetizer counts the cycles a packet waits for its operands (the NOPs
// the latency resolver puts before it). It counted packets only, so after
// the wait for the upper half of the division's mul.i32 it still took the
// ld_g, ready since its gen_addr, for 3 cycles from ready, and put it with
// the mul.i32 by 640 that waits for the shr: the ld_g issued 4 cycles late.

void main(tensor in, tensor out, int i) {
  const int a = s_i32_ld_g(gen_addr((int5){i, 0, 0, 0, 0}, in));
  const int q = i / 640;
  s_i32_st_g(gen_addr((int5){q * 640, 1, 0, 0, 0}, out), a > 0 ? a : -a);
}

// CHECK:     mul.i32 upper32
// CHECK:     ld_g S{{[0-9]+}}, AD0; {{.*}}add.i32
// CHECK-NOT: ld_g
// CHECK:     mul.i32 S{{[0-9]+}}, S{{[0-9]+}}, 0x280
