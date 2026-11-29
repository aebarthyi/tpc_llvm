; RUN: opt -mtriple=tpc -mcpu=gaudi2 -passes=tpc-eliminate-redundant-linearity -S %s -o - | FileCheck %s

; Every order of a converted splat is the same vector, so a linear conversion
; of a constant or run-time splat becomes a plain one, whatever uses it. A
; non-splat source whose result leaves the function keeps the linear form.

; CHECK-LABEL: @zero(
; CHECK:       call <128 x float> @llvm.tpc.convert.v128f32.v128bf16.i1(<128 x bfloat> zeroinitializer,
; CHECK-NOT:   convert.linear
define <128 x float> @zero() {
entry:
  %r = call <128 x float> @llvm.tpc.convert.linear.v128f32.v128bf16.i1(<128 x bfloat> zeroinitializer, i8 1, i32 0, <128 x float> undef, i1 true, i1 false)
  ret <128 x float> %r
}

; CHECK-LABEL: @splat(
; CHECK:       call <128 x float> @llvm.tpc.convert.v128f32.v128bf16.i1(<128 x bfloat> %s,
; CHECK-NOT:   convert.linear
define <128 x float> @splat(bfloat %x) {
entry:
  %i = insertelement <128 x bfloat> poison, bfloat %x, i32 0
  %s = shufflevector <128 x bfloat> %i, <128 x bfloat> poison, <128 x i32> zeroinitializer
  %r = call <128 x float> @llvm.tpc.convert.linear.v128f32.v128bf16.i1(<128 x bfloat> %s, i8 1, i32 0, <128 x float> undef, i1 true, i1 false)
  ret <128 x float> %r
}

; CHECK-LABEL: @not_splat(
; CHECK:       call <128 x float> @llvm.tpc.convert.linear.v128f32.v128bf16.i1(<128 x bfloat> %v,
define <128 x float> @not_splat(<128 x bfloat> %v) {
entry:
  %r = call <128 x float> @llvm.tpc.convert.linear.v128f32.v128bf16.i1(<128 x bfloat> %v, i8 1, i32 0, <128 x float> undef, i1 true, i1 false)
  ret <128 x float> %r
}

declare <128 x float> @llvm.tpc.convert.linear.v128f32.v128bf16.i1(<128 x bfloat>, i8, i32, <128 x float>, i1, i1)
