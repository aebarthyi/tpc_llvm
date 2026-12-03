// RUN: %clang_cc1 -triple=tpc -emit-llvm -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s

// s_convert_i8_to_f16 and s_convert_i8_to_bf16 take a signed byte: the header
// declared a uint8_t source, so the instruction got the UINT8 data type (5)
// and converted -1 to 255. Habana's compiler gives INT8 (4).

__local__ half h;
__local__ bf16 b;

void main(char x) {
  h = s_convert_i8_to_f16(x);
  // CHECK: call half @llvm.tpc.convert.f16.i8.i1(i8 {{.*}}, i8 4, i32 2816,
  b = s_convert_i8_to_bf16(x);
  // CHECK: call bfloat @llvm.tpc.convert.bf16.i8.i1(i8 {{.*}}, i8 4, i32 256,
  h = s_convert_u8_to_f16(x);
  // CHECK: call half @llvm.tpc.convert.f16.i8.i1(i8 {{.*}}, i8 5, i32 2816,
}
