; RUN: opt -S -passes=jump-threading < %s | FileCheck %s --check-prefixes=CHECK,TPC
; RUN: opt -S -passes=jump-threading -mtriple=x86_64-unknown-linux-gnu < %s | FileCheck %s --check-prefixes=CHECK,OTHER

; A chain of if-else blocks whose conditions imply one another on one arm
; only, as gdn_fused_f8_pf's conv taps 'tt >= 0 ? x[tt] : state[tt + 3]'
; for tt = t - 3, t - 2, ...: t > 2 implies t > 1 on the true arm, nothing
; on the false one. Threading the true arm through the join keeps the
; branch and leaves a shape TPCUnbranch cannot predicate, so on TPC jump
; threading leaves the if-else alone.

target triple = "tpc"

declare <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32>, i8, i32, <64 x float>, i1, i1)

; CHECK-LABEL: @implied_on_one_arm(
; TPC-NOT:     .thread
; TPC:         a.end:
; TPC:           br i1 %c1, label %b.true, label %b.false
; OTHER:       a.end.thread:
define <64 x float> @implied_on_one_arm(i32 %t, <5 x i32> %x, <5 x i32> %s) {
entry:
  %c0 = icmp sgt i32 %t, 2
  br i1 %c0, label %a.true, label %a.false

a.true:
  %x0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %a.end

a.false:
  %s0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %s, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %a.end

a.end:
  %v0 = phi <64 x float> [ %x0, %a.true ], [ %s0, %a.false ]
  %c1 = icmp sgt i32 %t, 1
  br i1 %c1, label %b.true, label %b.false

b.true:
  %x1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %b.end

b.false:
  %s1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %s, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %b.end

b.end:
  %v1 = phi <64 x float> [ %x1, %b.true ], [ %s1, %b.false ]
  %r = fadd <64 x float> %v0, %v1
  ret <64 x float> %r
}

; The same condition twice is known on both arms: threading removes the
; second branch, on TPC too.
; CHECK-LABEL: @same_condition(
; CHECK:       entry:
; CHECK:         br i1 %c0, label %b.true, label %b.false
; CHECK-NOT:   a.end
define <64 x float> @same_condition(i32 %t, <5 x i32> %x, <5 x i32> %s) {
entry:
  %c0 = icmp sgt i32 %t, 2
  br i1 %c0, label %a.true, label %a.false

a.true:
  %x0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %a.end

a.false:
  %s0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %s, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %a.end

a.end:
  %v0 = phi <64 x float> [ %x0, %a.true ], [ %s0, %a.false ]
  br i1 %c0, label %b.true, label %b.false

b.true:
  %x1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %b.end

b.false:
  %s1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %s, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %b.end

b.end:
  %v1 = phi <64 x float> [ %x1, %b.true ], [ %s1, %b.false ]
  %r = fadd <64 x float> %v0, %v1
  ret <64 x float> %r
}

; An if without an else, as ds_rope's 'j < nv ? x[j] : 0' for j = 0, 1:
; once j >= nv the later tests are known false, and threading skips them,
; on TPC too.
; CHECK-LABEL: @if_without_else(
; CHECK:       entry:
; CHECK:         br i1 %c0, label %a.end, label %b.end
define <64 x float> @if_without_else(i32 %nv, <5 x i32> %x) {
entry:
  %c0 = icmp sgt i32 %nv, 0
  br i1 %c0, label %a.true, label %a.end

a.true:
  %x0 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 0, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %a.end

a.end:
  %v0 = phi <64 x float> [ %x0, %a.true ], [ zeroinitializer, %entry ]
  %c1 = icmp sgt i32 %nv, 1
  br i1 %c1, label %b.true, label %b.end

b.true:
  %x1 = call <64 x float> @llvm.tpc.ld.tnsr.v64f32.i1(<5 x i32> %x, i8 1, i32 0, <64 x float> undef, i1 true, i1 false)
  br label %b.end

b.end:
  %v1 = phi <64 x float> [ %x1, %b.true ], [ zeroinitializer, %a.end ]
  %r = fadd <64 x float> %v0, %v1
  ret <64 x float> %r
}
