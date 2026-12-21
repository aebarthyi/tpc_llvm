; RUN: opt -mtriple=tpc -passes='simplifycfg<hoist-common-insts>' -S %s | FileCheck %s

; GVN's PRE puts the step of the loop over y on the edge around the inner loop
; too, where the inner loop uses y + 1. As a PHI of two adds it kept the loop
; over y from being a hardware loop, and each y jumped over the side block
; (laplace3d). The add goes above the branch, wherever the other successor has
; it.

declare void @use(i32)

; CHECK-LABEL: @step(
; CHECK:       row:
; CHECK-NEXT:    [[Y:%.*]] = phi i32 [ 0, %entry ], [ [[NEXT:%.*]], %latch ]
; CHECK-NEXT:    [[NEXT]] = add nuw i32 [[Y]], 1
; CHECK-NEXT:    [[N8:%.*]] = shl i32 [[NEXT]], 3
; CHECK-NEXT:    br i1 %guard, label %inner, label %latch
; CHECK:       inner:
; CHECK-NEXT:    [[PREV:%.*]] = add i32 [[Y]], -1
; CHECK-NEXT:    call void @use(i32 [[PREV]])
; CHECK-NEXT:    call void @use(i32 [[N8]])
; CHECK-NEXT:    br label %latch
; CHECK:       latch:
; CHECK-NEXT:    call void @use(i32 [[N8]])
; CHECK-NEXT:    icmp eq i32 [[NEXT]], %n
define void @step(i32 %n, i1 %guard) {
entry:
  br label %row

row:
  %y = phi i32 [ 0, %entry ], [ %step, %latch ]
  br i1 %guard, label %inner, label %edge

edge:
  %pre = add nuw nsw i32 %y, 1
  %pre8 = shl i32 %pre, 3
  br label %latch

inner:
  %prev = add i32 %y, -1
  call void @use(i32 %prev)
  %next = add nuw i32 %y, 1
  %next8 = shl i32 %next, 3
  call void @use(i32 %next8)
  br label %latch

latch:
  %step = phi i32 [ %pre, %edge ], [ %next, %inner ]
  %step8 = phi i32 [ %pre8, %edge ], [ %next8, %inner ]
  call void @use(i32 %step8)
  %done = icmp eq i32 %step, %n
  br i1 %done, label %exit, label %row

exit:
  ret void
}

; Without the step of a loop the side block stays: hoisting it too made
; mla_gather take 1.05 times the cycles and x8_requant 1.9 times.
; CHECK-LABEL: @no_step(
; CHECK:       edge:
; CHECK-NEXT:    add nuw nsw i32 %y, 1
define i32 @no_step(i32 %y, i1 %guard) {
entry:
  br i1 %guard, label %inner, label %edge

edge:
  %pre = add nuw nsw i32 %y, 1
  br label %latch

inner:
  %prev = add i32 %y, -1
  call void @use(i32 %prev)
  %next = add nuw i32 %y, 1
  br label %latch

latch:
  %n = phi i32 [ %pre, %edge ], [ %next, %inner ]
  ret i32 %n
}

; So does one with an instruction of its own.
; CHECK-LABEL: @other_work(
; CHECK:       edge:
; CHECK-NEXT:    add i32 %y, 1
; CHECK-NEXT:    mul i32
define void @other_work(i32 %n, i1 %guard) {
entry:
  br label %row

row:
  %y = phi i32 [ 0, %entry ], [ %step, %latch ]
  br i1 %guard, label %inner, label %edge

edge:
  %pre = add i32 %y, 1
  %pre7 = mul i32 %pre, %y
  call void @use(i32 %pre7)
  br label %latch

inner:
  %prev = add i32 %y, -1
  call void @use(i32 %prev)
  %next = add i32 %y, 1
  br label %latch

latch:
  %step = phi i32 [ %pre, %edge ], [ %next, %inner ]
  %done = icmp eq i32 %step, %n
  br i1 %done, label %exit, label %row

exit:
  ret void
}
