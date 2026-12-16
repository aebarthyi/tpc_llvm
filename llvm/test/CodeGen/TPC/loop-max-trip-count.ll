; RUN: llc -march=tpc -mcpu=gaudi2 -O2 -stop-after=tpc-loop-max-trip-count %s -o - | FileCheck %s

; TPCLoopMaxTripCount records in the loop metadata the most iterations
; ScalarEvolution proves an innermost loop runs, for the machine pipeliner.
; DeepSeek V4's index_emit: from worker * 64 below 512 or 2048 by 1536, the
; compares unsigned since the index space offset is never negative. At most 2
; iterations; ScalarEvolution proves 3.

; CHECK-LABEL: define void @bounded(
; CHECK: br i1 %more, label %body, label %exit, !llvm.loop [[BOUNDED:![0-9]+]]
; CHECK-LABEL: define void @unbounded(
; CHECK: br i1 %more, label %body, label %exit{{$}}
; CHECK: [[BOUNDED]] = distinct !{[[BOUNDED]], [[MAX:![0-9]+]]}
; CHECK: [[MAX]] = !{!"llvm.loop.tpc.max_trip_count", i32 3}

define void @bounded(ptr addrspace(1) %p, i1 %blocks) {
entry:
  %offset = call <5 x i32> @llvm.tpc.get.index.space.offset()
  %w = extractelement <5 x i32> %offset, i32 0
  %start = shl nuw nsw i32 %w, 6
  %width = select i1 %blocks, i32 2048, i32 512
  %enter = icmp samesign ult i32 %start, %width
  br i1 %enter, label %body, label %exit

body:
  %i = phi i32 [ %start, %entry ], [ %next, %body ]
  %a = getelementptr i32, ptr addrspace(1) %p, i32 %i
  store i32 %i, ptr addrspace(1) %a
  %next = add nuw nsw i32 %i, 1536
  %more = icmp samesign ult i32 %next, %width
  br i1 %more, label %body, label %exit

exit:
  ret void
}

; Nothing bounds a loop up to a parameter.
define void @unbounded(ptr addrspace(1) %p, i32 %start, i32 %n) {
entry:
  %enter = icmp slt i32 %start, %n
  br i1 %enter, label %body, label %exit

body:
  %i = phi i32 [ %start, %entry ], [ %next, %body ]
  %a = getelementptr i32, ptr addrspace(1) %p, i32 %i
  store i32 %i, ptr addrspace(1) %a
  %next = add nsw i32 %i, 1
  %more = icmp slt i32 %next, %n
  br i1 %more, label %body, label %exit

exit:
  ret void
}

declare <5 x i32> @llvm.tpc.get.index.space.offset()
