// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --implicit-check-not=or.i8 --implicit-check-not=and.i8

// A shuffle control made of one byte is passed in a scalar register as the
// byte times 0x01010101. An 8-bit value sits in a 32-bit register whose upper
// bits are unknown, so it is masked with 0xff first. When the byte comes from a
// 32-bit value whose upper 24 bits are known to be zero, the mask is left out,
// and an 8-bit or/and with a constant is done on the 32-bit value instead
// (moe_w4_comb's lane pattern: 4 cycles less on the way to the shuffle).

void main(tensor in, tensor out, int k, int j) {
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);
  uchar256 a = (unsigned char)((unsigned)k >> 24);
  uchar256 b = (unsigned char)(((k & 0x60) | (j & 7)) | 0x80);
  uchar256 d = (unsigned char)(k & 0x3f);
  uchar256 e = (unsigned char)(k + j);
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, a, 0, x));
  c[1] = 1;
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, b, 0, x));
  c[1] = 2;
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, d, 0, x));
  c[1] = 3;
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, e, 0, x));
}

// a: k >> 24 has no upper bits.
// CHECK-DAG: shr.i32 [[A:%S[0-9]+]], %S{{[0-9]+}}, 0x18
// CHECK-DAG: mul.i32 {{%S[0-9]+}}, [[A]], 0x1010101
// b: the 0x80 joins with a 32-bit or.
// CHECK-DAG: or.i32 [[B:%S[0-9]+]], %S{{[0-9]+}}, 0x80
// CHECK-DAG: mul.i32 {{%S[0-9]+}}, [[B]], 0x1010101
// d: the 8-bit and is the mask.
// CHECK-DAG: and.i32 [[D:%S[0-9]+]], %S{{[0-9]+}}, 0x3f
// CHECK-DAG: mul.i32 {{%S[0-9]+}}, [[D]], 0x1010101
// e: k + j can have upper bits, so it keeps the mask.
// CHECK-DAG: add.i32 [[E:%S[0-9]+]], %S{{[0-9]+}}, %S{{[0-9]+}}
// CHECK-DAG: and.i32 [[EM:%S[0-9]+]], [[E]], 0xff
// CHECK-DAG: mul.i32 {{%S[0-9]+}}, [[EM]], 0x1010101
