; A predicate vector chosen by a scalar condition (bool256 r = n ? a : b):
; a predicated MOV of the predicate register, as Habana's compiler emits.
; It could not be selected before, as a SELECT (-O0) or a SELECT_CC (-O2).

; RUN: llc -march=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s
; RUN: llc -march=tpc -mcpu=gaudi2 -O0 %s -o - | FileCheck %s --check-prefix=O0

; CHECK-LABEL: main:
; CHECK-DAG:   cmp_eq.i32 [[SP:%SP[0-9]+]], %S0, 0x0
; CHECK-DAG:   cmp_grt.i32 [[GRT:%VP[0-9]+]], %V{{[0-9]+}}, 0x0
; CHECK-DAG:   cmp_less.i32 [[LESS:%VP[0-9]+]], %V{{[0-9]+}}, 0x5
; CHECK:       mov [[LESS]], [[GRT]], ![[SP]]
; CHECK:       add.i32 {{.*}}, [[LESS]]
; O0-LABEL:    main:
; O0:          mov %VP{{[0-9]+}}, %VP{{[0-9]+}}, {{!?}}%SP{{[0-9]+}}

target triple = "tpc"

define void @main(i32 %n) #0 {
entry:
  %0 = tail call <64 x i32> @llvm.tpc.ld.tnsr.v64i32.i1(<5 x i32> zeroinitializer, i8 0, i32 0, <64 x i32> undef, i1 true, i1 false)
  %1 = tail call <256 x i1> @llvm.tpc.cmp.grt.v256i1.v64i32.i32.i1(<64 x i32> %0, i32 0, i8 2, i32 0, <256 x i1> undef, i1 true, i1 false)
  %2 = tail call <256 x i1> @llvm.tpc.cmp.less.v256i1.v64i32.i32.i1(<64 x i32> %0, i32 5, i8 2, i32 0, <256 x i1> undef, i1 true, i1 false)
  %tobool.not = icmp eq i32 %n, 0
  %cond = select i1 %tobool.not, <256 x i1> %2, <256 x i1> %1
  %3 = tail call <64 x i32> @llvm.tpc.add.v64i32.v64i32.v64i32.v256i1(<64 x i32> %0, <64 x i32> splat (i32 1), i8 2, i32 0, <64 x i32> %0, <256 x i1> %cond, i1 false)
  tail call void @llvm.tpc.st.tnsr.v64i32(<5 x i32> zeroinitializer, i8 0, <64 x i32> %3, i32 0, i1 true, i1 false)
  ret void
}

declare <64 x i32> @llvm.tpc.ld.tnsr.v64i32.i1(<5 x i32>, i8, i32, <64 x i32>, i1, i1)
declare <256 x i1> @llvm.tpc.cmp.grt.v256i1.v64i32.i32.i1(<64 x i32>, i32, i8, i32, <256 x i1>, i1, i1)
declare <256 x i1> @llvm.tpc.cmp.less.v256i1.v64i32.i32.i1(<64 x i32>, i32, i8, i32, <256 x i1>, i1, i1)
declare <64 x i32> @llvm.tpc.add.v64i32.v64i32.v64i32.v256i1(<64 x i32>, <64 x i32>, i8, i32, <64 x i32>, <256 x i1>, i1)
declare void @llvm.tpc.st.tnsr.v64i32(<5 x i32>, i8, <64 x i32>, i32, i1, i1)

attributes #0 = { "tpc-kernel"="true" }
