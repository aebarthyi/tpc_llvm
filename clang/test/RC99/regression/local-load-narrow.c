// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck %s

// LD_L reads the aligned 32-bit word of scalar local memory whatever the low
// bits of the address, so the upper half or byte of a word must be loaded as
// the word and shifted. The DAGCombiner narrowed `(unsigned short)(t >> 16)`
// into a 16-bit load at the word address + 2, which gave the low half
// (TPCTargetLowering::shouldReduceLoadWidth). tpc/difftest's
// local_word_high_bits.c checks the values.

__local__ unsigned t[4];

void main(tensor o16, tensor o8, int k) {
  int5 c = 0;
  v_u16_st_tnsr(c, o16, (ushort128)(unsigned short)(t[k & 3] >> 16));
  v_u8_st_tnsr(c, o8, (uchar256)(unsigned char)(t[(k + 1) & 3] >> 24));
}

// CHECK-DAG: shr.i32 {{.*}}, 0x10
// CHECK-DAG: shr.i32 {{.*}}, 0x18
