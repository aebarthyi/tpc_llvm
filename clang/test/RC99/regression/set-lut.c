// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck --check-prefix=GAUDI2 %s
// RUN: %tpc_clang -march=greco -O2 -S %s -o - | FileCheck --check-prefix=GRECO %s
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck --check-prefix=GAUDI3 %s

// set_lut_32/64/128/256(tensor) point the LUT base address of that LUT size
// at a tensor: Habana's compiler reads the two words of the tensor's base
// address from its descriptor and writes them to the LUT base register pair.
// The 1Cat DeepSeek V4 top-k router uses set_lut_32; the fork's tpc-special.h
// did not declare these functions.

void main(tensor a, tensor b, tensor c) {
  set_lut_32(2);
  set_lut_64(1);
  set_lut_128(0);
  set_lut_256(2);
}

// GAUDI2: ld_l mmio [[L0:%S[0-9]+]], 0xa0
// GAUDI2: ld_l mmio [[H0:%S[0-9]+]], 0xa4
// GAUDI2: st_l mmio 0xcc0, [[L0]]
// GAUDI2: st_l mmio 0xcc4, [[H0]]
// GAUDI2: ld_l mmio [[L1:%S[0-9]+]], 0x50
// GAUDI2: ld_l mmio [[H1:%S[0-9]+]], 0x54
// GAUDI2: st_l mmio 0xcc8, [[L1]]
// GAUDI2: st_l mmio 0xccc, [[H1]]
// GAUDI2: ld_l mmio [[L2:%S[0-9]+]], 0x0
// GAUDI2: ld_l mmio [[H2:%S[0-9]+]], 0x4
// GAUDI2: st_l mmio 0xcd0, [[L2]]
// GAUDI2: st_l mmio 0xcd4, [[H2]]
// GAUDI2: ld_l mmio [[L3:%S[0-9]+]], 0xa0
// GAUDI2: ld_l mmio [[H3:%S[0-9]+]], 0xa4
// GAUDI2: st_l mmio 0xcd8, [[L3]]
// GAUDI2: st_l mmio 0xcdc, [[H3]]

// GRECO: ld_l mmio [[L0:%S[0-9]+]], 0x70
// GRECO: ld_l mmio [[H0:%S[0-9]+]], 0x74
// GRECO: st_l mmio 0xcc0, [[L0]]
// GRECO: st_l mmio 0xcc4, [[H0]]
// GRECO: ld_l mmio {{%S[0-9]+}}, 0x38
// GRECO: st_l mmio 0xcc8,
// GRECO: st_l mmio 0xcd0,
// GRECO: st_l mmio 0xcd8,

// GAUDI3: ld_l mmio [[L0:%S[0-9]+]], 0x1020
// GAUDI3: ld_l mmio [[H0:%S[0-9]+]], 0x1024
// GAUDI3: st_l mmio 0xcc0, [[L0]]
// GAUDI3: st_l mmio 0xcc4, [[H0]]
// GAUDI3: ld_l mmio {{%S[0-9]+}}, 0x1010
// GAUDI3: st_l mmio 0xcc8,
// GAUDI3: ld_l mmio {{%S[0-9]+}}, 0x1000
// GAUDI3: st_l mmio 0xcd0,
// GAUDI3: st_l mmio 0xcd8,
