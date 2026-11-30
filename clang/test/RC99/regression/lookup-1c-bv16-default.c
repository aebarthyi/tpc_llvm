// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck %s

// A 16-bit LOOKUP_1C without a data type switch is BV16, as in Habana's
// compiler (its cast_packed_nf4_to_bf16 passes 0); the fork made it BV32.
// A 32-bit one stays BV32.

void main(tensor a, tensor out, tensor out32) {
  int5 c = 0;
  const ushort128 x = v_u16_ld_tnsr_b(c, a);
  v_bf16_st_tnsr(c, out, v_bf16_lookup_1c(x, 456, 0, 0, 1, 0));
  v_f32_st_tnsr(c, out32, v_f32_lookup_1c(v_u32_ld_tnsr_b(c, a), 456, 0, 0, 1, 0));
}

// CHECK-DAG: lookup_1c BV16
// CHECK-DAG: lookup_1c BV32
