; TPCSinkInvariantVectors moves loop invariant vector computations from a
; loop preheader to their uses in the loop, in the last spill retry of a
; kernel whose vector spills do not fit in its VLM ("tpc-sink-invariants",
; given by clang; -tpc-force-sink-invariant-vectors for every function).

; RUN: llc -march=tpc -mcpu=gaudi2 -O2 -stop-after=tpc-sink-invariant-vectors %s -o - | FileCheck %s
; RUN: llc -march=tpc -mcpu=gaudi2 -O2 -stop-after=tpc-sink-invariant-vectors -tpc-force-sink-invariant-vectors %s -o - | FileCheck %s --check-prefix=FORCE

target triple = "tpc"

declare <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32>, i8, i32, <64 x float>, i1, i1)
declare void @llvm.tpc.st.tnsr.v64f32(<5 x i32>, i8, <64 x float>, i32, i1, i1)

; The weight load and its square move to their use, the square first, then
; the load before it.
; CHECK-LABEL: define void @sink(
; CHECK:       entry:
; CHECK-NOT:   ld.tnsr
; CHECK:       loop:
; CHECK:         %x = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c, i8 0,
; CHECK-NEXT:    %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1,
; CHECK-NEXT:    %w2 = fmul <64 x float> %w, %w
; CHECK-NEXT:    %y = fmul <64 x float> %x, %w2
define void @sink(i32 %n) #0 {
entry:
  %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %w2 = fmul <64 x float> %w, %w
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %c = insertelement <5 x i32> zeroinitializer, i32 %i, i64 1
  %x = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %y = fmul <64 x float> %x, %w2
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c, i8 2, <64 x float> %y, i32 0, i1 true, i1 false)
  %i.next = add nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; Used only inside the inner loop: the load goes to the inner loop's
; preheader, once per outer iteration, not into the inner loop.
; CHECK-LABEL: define void @inner(
; CHECK:       entry:
; CHECK-NOT:   ld.tnsr
; CHECK:       outer:
; CHECK:         %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1,
; CHECK-NEXT:    br label %inner.loop
; CHECK:       inner.loop:
; CHECK-NOT:   i8 1,
; CHECK:       outer.latch:
define void @inner(i32 %n, i32 %m) #0 {
entry:
  %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %outer

outer:
  %i = phi i32 [ 0, %entry ], [ %i.next, %outer.latch ]
  %c0 = insertelement <5 x i32> zeroinitializer, i32 %i, i64 1
  br label %inner.loop

inner.loop:
  %j = phi i32 [ 0, %outer ], [ %j.next, %inner.loop ]
  %c = insertelement <5 x i32> %c0, i32 %j, i64 2
  %x = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %y = fmul <64 x float> %x, %w
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c, i8 2, <64 x float> %y, i32 0, i1 true, i1 false)
  %j.next = add nsw i32 %j, 1
  %j.done = icmp eq i32 %j.next, %m
  br i1 %j.done, label %outer.latch, label %inner.loop

outer.latch:
  %i.next = add nsw i32 %i, 1
  %i.done = icmp eq i32 %i.next, %n
  br i1 %i.done, label %exit, label %outer

exit:
  ret void
}

; Without the attribute nothing moves, unless forced.
; CHECK-LABEL: define void @no_attr(
; CHECK:       entry:
; CHECK-NEXT:    %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(
; FORCE-LABEL: define void @no_attr(
; FORCE:       entry:
; FORCE-NOT:   ld.tnsr
; FORCE:       loop:
define void @no_attr(i32 %n) {
entry:
  %w = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %c = insertelement <5 x i32> zeroinitializer, i32 %i, i64 1
  %x = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %y = fmul <64 x float> %x, %w
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> %c, i8 2, <64 x float> %y, i32 0, i1 true, i1 false)
  %i.next = add nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; A value also used after the loop, or by a phi of the loop, stays.
; CHECK-LABEL: define void @stay(
; CHECK:       entry:
; CHECK-NEXT:    %a = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(
; CHECK-NEXT:    %b = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(
define void @stay(i32 %n) #0 {
entry:
  %a = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> zeroinitializer, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  %b = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> <i32 64, i32 0, i32 0, i32 0, i32 0>, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %acc = phi <64 x float> [ %b, %entry ], [ %y, %loop ]
  %c = insertelement <5 x i32> zeroinitializer, i32 %i, i64 1
  %x = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %c, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  %t = fmul <64 x float> %x, %a
  %y = fadd <64 x float> %acc, %t
  %i.next = add nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  %r = fadd <64 x float> %y, %a
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> zeroinitializer, i8 2, <64 x float> %r, i32 0, i1 true, i1 false)
  ret void
}

attributes #0 = { "tpc-sink-invariants" }
