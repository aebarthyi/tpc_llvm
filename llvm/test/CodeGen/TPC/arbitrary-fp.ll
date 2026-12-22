; RUN: opt -mtriple=tpc -mcpu=gaudi2 -passes=tpc-expand-arbitrary-fp -S %s | FileCheck %s

; Conversions of the MX formats, which gaudi2 only stores.

; CHECK-NOT: call {{.*}}arbitrary.fp

; e4m3fn converts through f8_143, twice: the codes that has no value for, and
; a flag that raises their exponent.
; CHECK-LABEL: define <256 x float> @from_e4m3fn_f32(
; CHECK-COUNT-2: call <256 x float> @llvm.tpc.convert.v256f32.v256f8_143.i1(
; CHECK:         ret <256 x float>
define <256 x float> @from_e4m3fn_f32(<256 x i8> %c) {
  %r = call <256 x float> @llvm.convert.from.arbitrary.fp.v256f32.v256i8(<256 x i8> %c, metadata !"Float8E4M3FN")
  ret <256 x float> %r
}

; One register of bf16: the other half of the conversion is not used.
; CHECK-LABEL: define <128 x bfloat> @from_e8m0fnu_bf16(
; CHECK:         call <256 x i16> @llvm.tpc.convert.linear.v256i16.v256i8.i1(<256 x i8> %c
; CHECK:         ret <128 x bfloat>
define <128 x bfloat> @from_e8m0fnu_bf16(<256 x i8> %c) {
  %low = shufflevector <256 x i8> %c, <256 x i8> poison, <128 x i32> <i32 0, i32 1, i32 2, i32 3, i32 4, i32 5, i32 6, i32 7, i32 8, i32 9, i32 10, i32 11, i32 12, i32 13, i32 14, i32 15, i32 16, i32 17, i32 18, i32 19, i32 20, i32 21, i32 22, i32 23, i32 24, i32 25, i32 26, i32 27, i32 28, i32 29, i32 30, i32 31, i32 32, i32 33, i32 34, i32 35, i32 36, i32 37, i32 38, i32 39, i32 40, i32 41, i32 42, i32 43, i32 44, i32 45, i32 46, i32 47, i32 48, i32 49, i32 50, i32 51, i32 52, i32 53, i32 54, i32 55, i32 56, i32 57, i32 58, i32 59, i32 60, i32 61, i32 62, i32 63, i32 64, i32 65, i32 66, i32 67, i32 68, i32 69, i32 70, i32 71, i32 72, i32 73, i32 74, i32 75, i32 76, i32 77, i32 78, i32 79, i32 80, i32 81, i32 82, i32 83, i32 84, i32 85, i32 86, i32 87, i32 88, i32 89, i32 90, i32 91, i32 92, i32 93, i32 94, i32 95, i32 96, i32 97, i32 98, i32 99, i32 100, i32 101, i32 102, i32 103, i32 104, i32 105, i32 106, i32 107, i32 108, i32 109, i32 110, i32 111, i32 112, i32 113, i32 114, i32 115, i32 116, i32 117, i32 118, i32 119, i32 120, i32 121, i32 122, i32 123, i32 124, i32 125, i32 126, i32 127>
  %r = call <128 x bfloat> @llvm.convert.from.arbitrary.fp.v128bf16.v128i8(<128 x i8> %low, metadata !"Float8E8M0FNU")
  ret <128 x bfloat> %r
}

; One code to a byte: the high half of the byte does not matter, no and.
; CHECK-LABEL: define <256 x bfloat> @from_e2m1fn_bf16(
; CHECK-NOT:     trunc
; CHECK:         call <256 x bfloat> @llvm.tpc.convert.v256bf16.v256f8_143.i1(
define <256 x bfloat> @from_e2m1fn_bf16(<256 x i8> %b) {
  %c = trunc <256 x i8> %b to <256 x i4>
  %r = call <256 x bfloat> @llvm.convert.from.arbitrary.fp.v256bf16.v256i4(<256 x i4> %c, metadata !"Float4E2M1FN")
  ret <256 x bfloat> %r
}

; Packed: 512 codes in 256 bytes.
; CHECK-LABEL: define <512 x bfloat> @from_e2m1fn_packed(
; CHECK-NOT:     i4>
; CHECK-COUNT-2: call <256 x bfloat> @llvm.tpc.convert.v256bf16.v256f8_143.i1(
; CHECK:         ret <512 x bfloat>
define <512 x bfloat> @from_e2m1fn_packed(<256 x i8> %b) {
  %c = bitcast <256 x i8> %b to <512 x i4>
  %r = call <512 x bfloat> @llvm.convert.from.arbitrary.fp.v512bf16.v512i4(<512 x i4> %c, metadata !"Float4E2M1FN")
  ret <512 x bfloat> %r
}

; Above 120 the code comes from x / 2, saturated.
; CHECK-LABEL: define <256 x i8> @to_e4m3fn_bf16(
; CHECK:         fmul <128 x bfloat> {{.*}}, splat (bfloat 5.000000e-01)
; CHECK-COUNT-2: call <256 x f8_143> @llvm.tpc.convert.linear.v256f8_143.v256bf16.i1(
; CHECK:         ret <256 x i8>
define <256 x i8> @to_e4m3fn_bf16(<256 x bfloat> %x) {
  %r = call <256 x i8> @llvm.convert.to.arbitrary.fp.v256i8.v256bf16(<256 x bfloat> %x, metadata !"Float8E4M3FN", metadata !"round.tonearest", i1 true)
  ret <256 x i8> %r
}

; CHECK-LABEL: define <256 x i8> @to_e2m1fn_packed(
; CHECK-NOT:     i4>
; CHECK:         ret <256 x i8>
define <256 x i8> @to_e2m1fn_packed(<512 x bfloat> %x) {
  %c = call <512 x i4> @llvm.convert.to.arbitrary.fp.v512i4.v512bf16(<512 x bfloat> %x, metadata !"Float4E2M1FN", metadata !"round.tonearest", i1 true)
  %r = bitcast <512 x i4> %c to <256 x i8>
  ret <256 x i8> %r
}

; CHECK-LABEL: define void @store_packed(
; CHECK:         store <256 x i8> {{.*}}, ptr addrspace(2) %p, align 256
define void @store_packed(<512 x bfloat> %x, ptr addrspace(2) %p) {
  %c = call <512 x i4> @llvm.convert.to.arbitrary.fp.v512i4.v512bf16(<512 x bfloat> %x, metadata !"Float4E2M1FN", metadata !"round.tonearest", i1 true)
  store <512 x i4> %c, ptr addrspace(2) %p, align 256
  ret void
}

; Scalars in the scalar unit.
; CHECK-LABEL: define float @from_e4m3fn_scalar(
; CHECK-NOT:     <
; CHECK:         ret float
define float @from_e4m3fn_scalar(i8 %c) {
  %r = call float @llvm.convert.from.arbitrary.fp.f32.i8(i8 %c, metadata !"Float8E4M3FN")
  ret float %r
}

; CHECK-LABEL: define i4 @to_e2m1fn_scalar(
; CHECK-NOT:     <
; CHECK:         ret i4
define i4 @to_e2m1fn_scalar(bfloat %x) {
  %r = call i4 @llvm.convert.to.arbitrary.fp.i4.bf16(bfloat %x, metadata !"Float4E2M1FN", metadata !"round.tonearest", i1 true)
  ret i4 %r
}
