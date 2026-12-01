// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O0 -c %s -o /dev/null
// RUN: not %tpc_clang -march=gaudi -O2 -fsyntax-only %s 2>&1 | FileCheck --check-prefix=GAUDI %s

// tpc-lane.h, which tpc-special.h includes: every function, on gaudi2 only.

void main(tensor in, tensor out, int n) {
  int5 c = {0, 0, 0, 0, 0};
  c[1] = 0;
  v_bf16_st_tnsr(c, out, v_broadcast_element_bf16(v_bf16_ld_tnsr_b(c, in), n));
  c[1] = 1;
  v_f16_st_tnsr(c, out, v_broadcast_element_f16(v_f16_ld_tnsr_b(c, in), n));
  c[1] = 2;
  v_f8_st_tnsr(c, out, v_broadcast_element_f8_143(v_f8_ld_tnsr_b(c, in), n));
  c[1] = 3;
  v_h8_st_tnsr(c, out, v_broadcast_element_f8_152(v_h8_ld_tnsr_b(c, in), n));
  c[1] = 4;
  v_i16_st_tnsr(c, out, v_broadcast_element_i16(v_i16_ld_tnsr_b(c, in), n));
  c[1] = 5;
  v_i32_st_tnsr(c, out, v_broadcast_element_i32(v_i32_ld_tnsr_b(c, in), n));
  c[1] = 6;
  v_i8_st_tnsr(c, out, v_broadcast_element_i8(v_i8_ld_tnsr_b(c, in), n));
  c[1] = 7;
  v_u16_st_tnsr(c, out, v_broadcast_element_u16(v_u16_ld_tnsr_b(c, in), n));
  c[1] = 8;
  v_u32_st_tnsr(c, out, v_broadcast_element_u32(v_u32_ld_tnsr_b(c, in), n));
  c[1] = 9;
  v_u8_st_tnsr(c, out, v_broadcast_element_u8(v_u8_ld_tnsr_b(c, in), n));
  c[1] = 10;
  v_bf16_st_tnsr(c, out, v_element_shift_down_bf16(v_bf16_ld_tnsr_b(c, in), n));
  c[1] = 11;
  v_f16_st_tnsr(c, out, v_element_shift_down_f16(v_f16_ld_tnsr_b(c, in), n));
  c[1] = 12;
  v_f32_st_tnsr(c, out, v_element_shift_down_f32(v_f32_ld_tnsr_b(c, in), n));
  c[1] = 13;
  v_i16_st_tnsr(c, out, v_element_shift_down_i16(v_i16_ld_tnsr_b(c, in), n));
  c[1] = 14;
  v_i32_st_tnsr(c, out, v_element_shift_down_i32(v_i32_ld_tnsr_b(c, in), n));
  c[1] = 15;
  v_i8_st_tnsr(c, out, v_element_shift_down_i8(v_i8_ld_tnsr_b(c, in), n));
  c[1] = 16;
  v_u16_st_tnsr(c, out, v_element_shift_down_u16(v_u16_ld_tnsr_b(c, in), n));
  c[1] = 17;
  v_u32_st_tnsr(c, out, v_element_shift_down_u32(v_u32_ld_tnsr_b(c, in), n));
  c[1] = 18;
  v_u8_st_tnsr(c, out, v_element_shift_down_u8(v_u8_ld_tnsr_b(c, in), n));
  c[1] = 19;
  v_bf16_st_tnsr(c, out, v_element_shift_up_bf16(v_bf16_ld_tnsr_b(c, in), n));
  c[1] = 20;
  v_f16_st_tnsr(c, out, v_element_shift_up_f16(v_f16_ld_tnsr_b(c, in), n));
  c[1] = 21;
  v_i16_st_tnsr(c, out, v_element_shift_up_i16(v_i16_ld_tnsr_b(c, in), n));
  c[1] = 22;
  v_i32_st_tnsr(c, out, v_element_shift_up_i32(v_i32_ld_tnsr_b(c, in), n));
  c[1] = 23;
  v_i8_st_tnsr(c, out, v_element_shift_up_i8(v_i8_ld_tnsr_b(c, in), n));
  c[1] = 24;
  v_u16_st_tnsr(c, out, v_element_shift_up_u16(v_u16_ld_tnsr_b(c, in), n));
  c[1] = 25;
  v_u32_st_tnsr(c, out, v_element_shift_up_u32(v_u32_ld_tnsr_b(c, in), n));
  c[1] = 26;
  v_u8_st_tnsr(c, out, v_element_shift_up_u8(v_u8_ld_tnsr_b(c, in), n));
  c[1] = 27;
  v_bf16_st_tnsr(c, out, v_element_shift_xor_bf16(v_bf16_ld_tnsr_b(c, in), n));
  c[1] = 28;
  v_f16_st_tnsr(c, out, v_element_shift_xor_f16(v_f16_ld_tnsr_b(c, in), n));
  c[1] = 29;
  v_f32_st_tnsr(c, out, v_element_shift_xor_f32(v_f32_ld_tnsr_b(c, in), n));
  c[1] = 30;
  v_i16_st_tnsr(c, out, v_element_shift_xor_i16(v_i16_ld_tnsr_b(c, in), n));
  c[1] = 31;
  v_i32_st_tnsr(c, out, v_element_shift_xor_i32(v_i32_ld_tnsr_b(c, in), n));
  c[1] = 32;
  v_i8_st_tnsr(c, out, v_element_shift_xor_i8(v_i8_ld_tnsr_b(c, in), n));
  c[1] = 33;
  v_u16_st_tnsr(c, out, v_element_shift_xor_u16(v_u16_ld_tnsr_b(c, in), n));
  c[1] = 34;
  v_u32_st_tnsr(c, out, v_element_shift_xor_u32(v_u32_ld_tnsr_b(c, in), n));
  c[1] = 35;
  v_u8_st_tnsr(c, out, v_element_shift_xor_u8(v_u8_ld_tnsr_b(c, in), n));
}

// CHECK: shuffle
// CHECK: mov_dg all
// CHECK: halt

// GAUDI: error: call to undeclared function 'v_broadcast_element_bf16'
