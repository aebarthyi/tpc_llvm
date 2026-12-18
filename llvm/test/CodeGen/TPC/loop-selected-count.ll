; RUN: llc -march=tpc -mcpu=gaudi2 -O2 -stop-after=tpc-loop-max-trip-count %s -o - | FileCheck %s

; A loop over the items an earlier loop selected (moe_combine_p: the experts
; of a token that are local, j < nk) is marked: it runs a few times, often
; once or twice, and the pipeliner's prologue and epilogue do not pay there.
; A loop over the rest, from the count to a bound (accept_tree), is not.

; CHECK-LABEL: define void @selected(
; CHECK: br i1 %again, label %pick, label %picked, !llvm.loop [[PICK:![0-9]+]]
; CHECK: br i1 %more, label %use, label %exit, !llvm.loop [[USE:![0-9]+]]
; CHECK-LABEL: define void @rest(
; CHECK: br i1 %more, label %fill, label %exit{{$}}
; CHECK: [[PICK]] = distinct !{[[PICK]], [[MAX:![0-9]+]]}
; CHECK: [[USE]] = distinct !{[[USE]], [[MAX]], [[MARK:![0-9]+]]}
; CHECK: [[MARK]] = !{!"llvm.loop.tpc.selected_count", i32 0}

define void @selected(ptr addrspace(1) %ids, ptr addrspace(1) %p, i32 %k, i32 %e) {
entry:
  %enter = icmp sgt i32 %k, 0
  br i1 %enter, label %pick, label %exit

pick:
  %i = phi i32 [ 0, %entry ], [ %inext, %latch ]
  %nk = phi i32 [ 0, %entry ], [ %nk.next, %latch ]
  %a = getelementptr i32, ptr addrspace(1) %ids, i32 %i
  %id = load i32, ptr addrspace(1) %a
  %local = icmp ult i32 %id, %e
  br i1 %local, label %take, label %latch

take:
  %nk1 = add nsw i32 %nk, 1
  br label %latch

latch:
  %nk.next = phi i32 [ %nk1, %take ], [ %nk, %pick ]
  %inext = add nsw i32 %i, 1
  %again = icmp slt i32 %inext, %k
  br i1 %again, label %pick, label %picked

picked:
  %any = icmp sgt i32 %nk.next, 0
  br i1 %any, label %use, label %exit

use:
  %j = phi i32 [ 0, %picked ], [ %jnext, %use ]
  %b = getelementptr i32, ptr addrspace(1) %p, i32 %j
  store i32 %j, ptr addrspace(1) %b
  %jnext = add nsw i32 %j, 1
  %more = icmp slt i32 %jnext, %nk.next
  br i1 %more, label %use, label %exit

exit:
  ret void
}

define void @rest(ptr addrspace(1) %ids, ptr addrspace(1) %p, i32 %k, i32 %e, i32 %f) {
entry:
  %enter = icmp sgt i32 %k, 0
  br i1 %enter, label %pick, label %exit

pick:
  %i = phi i32 [ 0, %entry ], [ %inext, %latch ]
  %nk = phi i32 [ 0, %entry ], [ %nk.next, %latch ]
  %a = getelementptr i32, ptr addrspace(1) %ids, i32 %i
  %id = load i32, ptr addrspace(1) %a
  %local = icmp ult i32 %id, %e
  br i1 %local, label %take, label %latch

take:
  %nk1 = add nsw i32 %nk, 1
  br label %latch

latch:
  %nk.next = phi i32 [ %nk1, %take ], [ %nk, %pick ]
  %inext = add nsw i32 %i, 1
  %again = icmp slt i32 %inext, %k
  br i1 %again, label %pick, label %picked

picked:
  %any = icmp slt i32 %nk.next, %f
  br i1 %any, label %fill, label %exit

fill:
  %j = phi i32 [ %nk.next, %picked ], [ %jnext, %fill ]
  %b = getelementptr i32, ptr addrspace(1) %p, i32 %j
  store i32 -1, ptr addrspace(1) %b
  %jnext = add nsw i32 %j, 1
  %more = icmp slt i32 %jnext, %f
  br i1 %more, label %fill, label %exit

exit:
  ret void
}
