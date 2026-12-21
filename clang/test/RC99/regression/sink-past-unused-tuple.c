// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o /dev/null -mllvm -print-before=machine-sink 2>&1 | FileCheck %s

// Only .v1 of the conversion is read, and the peephole optimizer makes its
// users read that register directly. The register tuple, now unused, stayed
// until after MachineSinking, where it was a use of the register in its block:
// nothing the register depends on could sink past a branch. In
// deepseek_v41_prefill_main_decode two decode chains ran one after the other
// for that, each waiting out its own latencies.

// CHECK:     IR Dump Before Machine code sinking
// CHECK:     SHUFFLEvvp
// CHECK-NOT: REG_SEQUENCE
// CHECK:     End machine code for function main

void main(tensor in, tensor key, tensor out) {
  uchar256 x = v_u8_ld_tnsr_b((int5){0}, in);
  x = v_u8_shuffle_b(x, v_u8_ld_tnsr_b((int5){0}, key), 0, x);
  const ushort128 y = convert_uchar256_to_ushort256(x, SW_LINEAR).v1;
  v_u16_st_tnsr((int5){0}, out, y + 3);
}
