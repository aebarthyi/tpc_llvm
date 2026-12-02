; A vector of 32 longs (ll32, ull32) is one vector register: TPCSplitI64
; makes each <32 x i64> value a <64 x i32>, element K in lanes 2K (low word)
; and 2K + 1 (high word): loads, stores, phis, selects, freezes, and, or, xor,
; and bitcasts. A <32 x i64> constant, or a <64 x i32> constant of two values
; in alternate lanes (which SelectionDAG cannot build), becomes a select of
; the two on the lane number, made once in the entry block.

; RUN: llc -march=tpc -mcpu=gaudi2 -O0 -stop-after=tpc-split-i64 %s -o - | FileCheck %s
; RUN: llc -march=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s --check-prefix=ASM

target triple = "tpc"

; CHECK-LABEL: define void @memory(
; CHECK:      %lane = call <64 x i32> @llvm.tpc.read.lane.id.v64i32.i1(
; CHECK-NEXT: [[ODD:%[0-9]+]] = and <64 x i32> %lane, splat (i32 1)
; CHECK-NEXT: %even = icmp eq <64 x i32> [[ODD]], zeroinitializer
; CHECK-NEXT: %words = select <64 x i1> %even, <64 x i32> splat (i32 2), <64 x i32> splat (i32 1)
; CHECK-NEXT: [[A:%a[0-9]*]] = load <64 x i32>, ptr addrspace(2) %m, align 256
; CHECK:      [[B:%b[0-9]*]] = load volatile <64 x i32>, ptr addrspace(2) %pb, align 256
; CHECK-NEXT: [[X:%x[0-9]*]] = xor <64 x i32> [[A]], [[B]]
; CHECK-NEXT: [[Y:%y[0-9]*]] = or <64 x i32> [[X]], %words
; CHECK-NEXT: [[F:%f[0-9]*]] = freeze <64 x i32> [[Y]]
; CHECK-NEXT: store <64 x i32> [[F]], ptr addrspace(2) %m, align 256
; CHECK-NOT:  i64>
; ASM-LABEL: memory:
; ASM:       READ {{.*}}V_LANE_ID_32
; ASM:       sel_eq.i32
define void @memory(ptr addrspace(2) %m, i32 %n) {
entry:
  %a = load <32 x i64>, ptr addrspace(2) %m, align 256
  %pb = getelementptr <32 x i64>, ptr addrspace(2) %m, i32 1
  %b = load volatile <32 x i64>, ptr addrspace(2) %pb, align 256
  %x = xor <32 x i64> %a, %b
  %y = or <32 x i64> %x, splat (i64 4294967298)
  %z = and <32 x i64> %y, splat (i64 -1)
  %f = freeze <32 x i64> %z
  store <32 x i64> %f, ptr addrspace(2) %m, align 256
  ret void
}

; CHECK-LABEL: define void @loop(
; CHECK:      %v = load <64 x i32>, ptr addrspace(2) %w, align 256
; CHECK:      [[ACC:%acc[0-9]*]] = phi <64 x i32> [ %v, %entry ], [ %w2, %body ]
; CHECK:      %w2 = add <64 x i32> [[ACC]], [[ACC]]
; CHECK:      [[S:%s[0-9]*]] = select i1 %big, <64 x i32> [[ACC]], <64 x i32> zeroinitializer
; CHECK-NEXT: store <64 x i32> [[S]], ptr addrspace(2) %w, align 256
; CHECK-NOT:  i64>
define void @loop(ptr addrspace(2) %w, i32 %n) {
entry:
  %v = load <64 x i32>, ptr addrspace(2) %w, align 256
  %l = bitcast <64 x i32> %v to <32 x i64>
  br label %body
body:
  %acc = phi <32 x i64> [ %l, %entry ], [ %next, %body ]
  %i = phi i32 [ 0, %entry ], [ %i1, %body ]
  %wa = bitcast <32 x i64> %acc to <64 x i32>
  %w2 = add <64 x i32> %wa, %wa
  %next = bitcast <64 x i32> %w2 to <32 x i64>
  %i1 = add i32 %i, 1
  %c = icmp ult i32 %i1, %n
  br i1 %c, label %body, label %exit
exit:
  %big = icmp ugt i32 %n, 7
  %s = select i1 %big, <32 x i64> %acc, <32 x i64> zeroinitializer
  %o = bitcast <32 x i64> %s to <64 x i32>
  store <64 x i32> %o, ptr addrspace(2) %w, align 256
  ret void
}

; One lane mask for both constants; all ones stays a constant.
; CHECK-LABEL: define void @constants(
; CHECK:      %even = icmp eq <64 x i32>
; CHECK-NEXT: [[K:%words[0-9]*]] = select <64 x i1> %even, <64 x i32> splat (i32 2), <64 x i32> splat (i32 1)
; CHECK-NEXT: [[P:%words[0-9]*]] = select <64 x i1> %even, <64 x i32> splat (i32 7), <64 x i32> splat (i32 9)
; CHECK-NEXT: store <64 x i32> [[K]], ptr addrspace(2) %w, align 256
; CHECK-NEXT: store <64 x i32> splat (i32 -1), ptr addrspace(2) %m, align 256
; CHECK:      %s = add <64 x i32> %v, [[P]]
; CHECK-NOT:  read.lane.id
; CHECK:      ret void
define void @constants(ptr addrspace(2) %w, ptr addrspace(2) %m) {
  %k = bitcast <32 x i64> splat (i64 4294967298) to <64 x i32>
  store <64 x i32> %k, ptr addrspace(2) %w, align 256
  store <32 x i64> splat (i64 -1), ptr addrspace(2) %m, align 256
  %v = load <64 x i32>, ptr addrspace(2) %w, align 256
  %s = add <64 x i32> %v, <i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9, i32 7, i32 9>
  store <64 x i32> %s, ptr addrspace(2) %w, align 256
  ret void
}
