// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s

// Instcombine makes (x << 8) + x on a ushort128 a mul by 257 and (u << 4) + u
// on a uchar256 a mul by 17. MUL.I16 / MUL.I8 give 32-bit products in a pair /
// quad; the fork stored the first register of it, and crashed at -O0 on the
// 8-bit one (copyPhysReg). As Habana's compiler: the 16-bit products are
// converted to int16 (saturating), the 8-bit ones masked to their low byte and
// converted to uint8. tpc/difftest's mul_i16_i8_vec.c checks the values.

void main(tensor a, tensor b, tensor out16, tensor out8) {
  int5 c = 0;
  ushort128 x = v_u16_ld_tnsr_b(c, a);
  v_u16_st_tnsr(c, out16, (x << 8) + x);
  uchar256 u = v_u8_ld_tnsr_b(c, b);
  v_u8_st_tnsr(c, out8, (u << 4) + u);
}

// CHECK-DAG: mul.i16 [[D:%D[0-9]+]], %V{{[0-9]+}}, 0x101
// CHECK-DAG: convert.i32 all_lanes target_type=int16 rhne %V{{[0-9]+}}, [[D]]
// CHECK-DAG: mul.i8 %A{{[0-9]+}}, %V{{[0-9]+}}, 0x11
// CHECK-DAG: and.u32 %V{{[0-9]+}}, %V{{[0-9]+}}, 0xff
// CHECK-DAG: convert.u32 all_lanes target_type=uint8 rhne
