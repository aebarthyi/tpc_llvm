// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// A shuffle control byte built with an 8-bit or (see
// shuffle-splat-control-known-byte.c). The or moves to the 32-bit value only
// when every use of the byte is a shuffle's control: b controls two shuffles
// and needs no mask; v is also stored as a vector, which needs the byte
// itself, so its or stays (one, not one of each width: dfl_conv).

void main(tensor in, tensor out, tensor bytes, int k, int j) {
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);
  float64 y = v_f32_ld_tnsr_b((int5){64, 0, 0, 0, 0}, in);
  uchar256 b = (unsigned char)(((k & 0x60) | (j & 7)) | 0x80);
  uchar256 v = (unsigned char)(((j & 0x60) | (k & 7)) | 0x81);
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, b, 0, x));
  c[1] = 1;
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(y, b, 0, y));
  c[1] = 2;
  v_f32_st_tnsr(c, out, v_f32_shuffle_b(x, v, 0, x));
  v_u8_st_tnsr(c, bytes, v);
}

// CHECK-NOT: or.i8 {{.*}}0x80
// CHECK-NOT: or.i32 {{.*}}0x81
// CHECK-DAG: or.i32 [[B:%S[0-9]+]], %S{{[0-9]+}}, 0x80
// CHECK-DAG: mul.i32 [[BC:%S[0-9]+]], [[B]], 0x1010101
// CHECK-DAG: shuffle.f32 %V{{[0-9]+}}, %V{{[0-9]+}}, [[BC]]
// CHECK-DAG: or.i8 [[V:%S[0-9]+]], %S{{[0-9]+}}, 0x81
// CHECK-DAG: mov.i8 %V{{[0-9]+}}, [[V]]
// CHECK-DAG: and.i32 [[VM:%S[0-9]+]], [[V]], 0xff
// CHECK-DAG: mul.i32 {{%S[0-9]+}}, [[VM]], 0x1010101
// CHECK-NOT: or.i8 {{.*}}0x80
// CHECK-NOT: or.i32 {{.*}}0x81
