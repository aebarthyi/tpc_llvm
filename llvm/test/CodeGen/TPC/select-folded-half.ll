; RUN: llc -march=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s

; LowerSELECT splits a select of a double vector into selects of its halves,
; and getNode folds a half whose arms are equal or poison. Here the lower half
; selects between poison and zero and folds to zero. LowerSELECT lowered the
; folded half as a select again and read a third operand it does not have:
; an assertion, or a crash in createOperands without assertions (the FlashMLA
; split-KV kernels of the 1Cat DeepSeek V4 kernel library, once their
; two-head loop is unrolled).

; The upper half is the load where %c holds and zero elsewhere; the lower half
; is zero.
; CHECK-LABEL: main:
; CHECK: ld_tnsr [[HI:%V[0-9]+]], 0x0,
; CHECK: mov.bf16 [[HI]], 0x0, !%SP{{[0-9]+}}
; CHECK: convert.bf16 all_lanes target_type=f8_143
; CHECK: mac.f8_143
; CHECK: st_tnsr 0x1,
; CHECK: halt

target triple = "tpc"

define void @main(i1 %c) {
entry:
  %l = tail call <128 x bfloat> @llvm.tpc.ld.tnsr.v128bf16.i1(<5 x i32> zeroinitializer, i8 0, i32 0, <128 x bfloat> zeroinitializer, i1 true, i1 false)
  %w = shufflevector <128 x bfloat> %l, <128 x bfloat> zeroinitializer, <256 x i32> <i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 poison, i32 0, i32 1, i32 2, i32 3, i32 4, i32 5, i32 6, i32 7, i32 8, i32 9, i32 10, i32 11, i32 12, i32 13, i32 14, i32 15, i32 16, i32 17, i32 18, i32 19, i32 20, i32 21, i32 22, i32 23, i32 24, i32 25, i32 26, i32 27, i32 28, i32 29, i32 30, i32 31, i32 32, i32 33, i32 34, i32 35, i32 36, i32 37, i32 38, i32 39, i32 40, i32 41, i32 42, i32 43, i32 44, i32 45, i32 46, i32 47, i32 48, i32 49, i32 50, i32 51, i32 52, i32 53, i32 54, i32 55, i32 56, i32 57, i32 58, i32 59, i32 60, i32 61, i32 62, i32 63, i32 64, i32 65, i32 66, i32 67, i32 68, i32 69, i32 70, i32 71, i32 72, i32 73, i32 74, i32 75, i32 76, i32 77, i32 78, i32 79, i32 80, i32 81, i32 82, i32 83, i32 84, i32 85, i32 86, i32 87, i32 88, i32 89, i32 90, i32 91, i32 92, i32 93, i32 94, i32 95, i32 96, i32 97, i32 98, i32 99, i32 100, i32 101, i32 102, i32 103, i32 104, i32 105, i32 106, i32 107, i32 108, i32 109, i32 110, i32 111, i32 112, i32 113, i32 114, i32 115, i32 116, i32 117, i32 118, i32 119, i32 120, i32 121, i32 122, i32 123, i32 124, i32 125, i32 126, i32 127>
  %q = select i1 %c, <256 x bfloat> %w, <256 x bfloat> zeroinitializer
  %f8 = tail call <256 x f8_143> @llvm.tpc.convert.v256f8_143.v256bf16.i1(<256 x bfloat> %q, i8 1, i32 3328, <256 x f8_143> undef, i1 true, i1 false)
  %acc = tail call <256 x float> @llvm.tpc.mac.v256f32.v256f8_143.i1(<256 x f8_143> %f8, <256 x f8_143> %f8, i8 13, i32 4, <256 x float> zeroinitializer, i1 true, i1 false)
  %part = shufflevector <256 x float> %acc, <256 x float> zeroinitializer, <64 x i32> <i32 64, i32 65, i32 66, i32 67, i32 68, i32 69, i32 70, i32 71, i32 72, i32 73, i32 74, i32 75, i32 76, i32 77, i32 78, i32 79, i32 80, i32 81, i32 82, i32 83, i32 84, i32 85, i32 86, i32 87, i32 88, i32 89, i32 90, i32 91, i32 92, i32 93, i32 94, i32 95, i32 96, i32 97, i32 98, i32 99, i32 100, i32 101, i32 102, i32 103, i32 104, i32 105, i32 106, i32 107, i32 108, i32 109, i32 110, i32 111, i32 112, i32 113, i32 114, i32 115, i32 116, i32 117, i32 118, i32 119, i32 120, i32 121, i32 122, i32 123, i32 124, i32 125, i32 126, i32 127>
  tail call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> zeroinitializer, i8 1, <64 x float> %part, i32 0, i1 true, i1 false)
  ret void
}

declare <128 x bfloat> @llvm.tpc.ld.tnsr.v128bf16.i1(<5 x i32>, i8, i32, <128 x bfloat>, i1, i1)
declare <256 x f8_143> @llvm.tpc.convert.v256f8_143.v256bf16.i1(<256 x bfloat>, i8, i32, <256 x f8_143>, i1, i1)
declare <256 x float> @llvm.tpc.mac.v256f32.v256f8_143.i1(<256 x f8_143>, <256 x f8_143>, i8, i32, <256 x float>, i1, i1)
declare void @llvm.tpc.st.tnsr.v64f32(<5 x i32>, i8, <64 x float>, i32, i1, i1)
