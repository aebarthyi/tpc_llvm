; Machine LICM and the tied income of TPC instructions. Each of the 16
; weight loads below is loop invariant, with its coordinates (set_indx).
; Almost every TPC instruction reads the income of its result, a tied use
; of an IMPLICIT_DEF, which machine LICM counted as the last use of a
; register: that cancelled the cost of the def, so it hoisted every weight,
; whatever the pressure (input_norm_bf16: 40 f32 weights, 157 vector
; spills). Tied uses no longer count, as in Habana's compiler, and the
; hoisting stops when the index registers of the coordinates are used. On
; gaudi2 that is 30 of them (I0, I1 and I32-I63 are reserved): 6 weights in
; the preheader, 10 in the loop. With the 64 of the register class, as in
; Habana's compiler, it hoisted 13.

; RUN: llc -mtriple=tpc -mcpu=gaudi2 -O2 -stop-after=early-machinelicm %s -o - | FileCheck %s
; RUN: llc -mtriple=tpc -mcpu=gaudi2 -O2 -stop-after=early-machinelicm -tpc-mlicm-reserved-limit=false %s -o - | FileCheck %s --check-prefix=CLASS

; CHECK-LABEL: bb.0.entry:
; CHECK-COUNT-6:  LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CHECK-NOT:      LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CHECK-LABEL: bb.1.loop:
; CHECK-COUNT-10: LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CHECK-NOT:      LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,

; CLASS-LABEL: bb.0.entry:
; CLASS-COUNT-13: LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CLASS-NOT:      LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CLASS-LABEL: bb.1.loop:
; CLASS-COUNT-3:  LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,
; CLASS-NOT:      LD_TNSRvp {{(killed )?}}%{{[0-9]+}}, 1, 0,

target triple = "tpc"

declare <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32>, i8, i32, <64 x float>, i1, i1)
declare void @llvm.tpc.st.tnsr.v64f32(<5 x i32>, i8, <64 x float>, i32, i1, i1)

define void @main(i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %c0 = insertelement <5 x i32> <i32 0, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c0, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 0, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y0 = fmul <64 x float> %x0, %w0
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c0, i8 2, <64 x float> %y0, i32 0, i1 true, i1 false)
  %c1 = insertelement <5 x i32> <i32 64, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c1, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 64, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y1 = fmul <64 x float> %x1, %w1
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c1, i8 2, <64 x float> %y1, i32 0, i1 true, i1 false)
  %c2 = insertelement <5 x i32> <i32 128, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x2 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c2, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w2 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 128, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y2 = fmul <64 x float> %x2, %w2
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c2, i8 2, <64 x float> %y2, i32 0, i1 true, i1 false)
  %c3 = insertelement <5 x i32> <i32 192, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x3 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c3, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w3 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 192, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y3 = fmul <64 x float> %x3, %w3
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c3, i8 2, <64 x float> %y3, i32 0, i1 true, i1 false)
  %c4 = insertelement <5 x i32> <i32 256, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x4 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c4, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w4 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 256, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y4 = fmul <64 x float> %x4, %w4
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c4, i8 2, <64 x float> %y4, i32 0, i1 true, i1 false)
  %c5 = insertelement <5 x i32> <i32 320, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x5 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c5, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w5 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 320, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y5 = fmul <64 x float> %x5, %w5
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c5, i8 2, <64 x float> %y5, i32 0, i1 true, i1 false)
  %c6 = insertelement <5 x i32> <i32 384, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x6 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c6, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w6 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 384, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y6 = fmul <64 x float> %x6, %w6
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c6, i8 2, <64 x float> %y6, i32 0, i1 true, i1 false)
  %c7 = insertelement <5 x i32> <i32 448, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x7 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c7, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w7 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 448, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y7 = fmul <64 x float> %x7, %w7
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c7, i8 2, <64 x float> %y7, i32 0, i1 true, i1 false)
  %c8 = insertelement <5 x i32> <i32 512, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x8 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c8, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w8 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 512, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y8 = fmul <64 x float> %x8, %w8
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c8, i8 2, <64 x float> %y8, i32 0, i1 true, i1 false)
  %c9 = insertelement <5 x i32> <i32 576, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x9 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c9, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w9 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 576, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y9 = fmul <64 x float> %x9, %w9
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c9, i8 2, <64 x float> %y9, i32 0, i1 true, i1 false)
  %c10 = insertelement <5 x i32> <i32 640, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x10 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c10, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w10 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 640, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y10 = fmul <64 x float> %x10, %w10
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c10, i8 2, <64 x float> %y10, i32 0, i1 true, i1 false)
  %c11 = insertelement <5 x i32> <i32 704, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x11 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c11, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w11 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 704, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y11 = fmul <64 x float> %x11, %w11
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c11, i8 2, <64 x float> %y11, i32 0, i1 true, i1 false)
  %c12 = insertelement <5 x i32> <i32 768, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x12 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c12, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w12 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 768, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y12 = fmul <64 x float> %x12, %w12
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c12, i8 2, <64 x float> %y12, i32 0, i1 true, i1 false)
  %c13 = insertelement <5 x i32> <i32 832, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x13 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c13, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w13 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 832, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y13 = fmul <64 x float> %x13, %w13
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c13, i8 2, <64 x float> %y13, i32 0, i1 true, i1 false)
  %c14 = insertelement <5 x i32> <i32 896, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x14 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c14, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w14 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 896, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y14 = fmul <64 x float> %x14, %w14
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c14, i8 2, <64 x float> %y14, i32 0, i1 true, i1 false)
  %c15 = insertelement <5 x i32> <i32 960, i32 poison, i32 0, i32 0, i32 0>, i32 %i, i64 1
  %x15 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c15, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %w15 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 960, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %y15 = fmul <64 x float> %x15, %w15
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c15, i8 2, <64 x float> %y15, i32 0, i1 true, i1 false)
  %i.next = add nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}
