; RUN: opt -mtriple=tpc -passes=globalizer -S %s | FileCheck %s

; The Globalizer replaces each alloca with a global in another address space.
; A phi of pointers into two allocas (SROA leaves one when it splits an array
; indexed by an unrolled loop's counter) got a new phi whose other incoming
; value still had the old pointer type: "All operands to PHI node must be the
; same type" (assertion; invalid IR without assertions), on the FlashMLA
; split-KV tiled kernel of the 1Cat DeepSeek V4 kernel library. That incoming
; value is now cast to the new address space until its own alloca is
; replaced, which removes the cast.

; CHECK-DAG: @a = private addrspace(2) global <64 x float> undef
; CHECK-DAG: @b = private addrspace(2) global <64 x float> undef
; CHECK-LABEL: define void @main(
; CHECK-NOT: alloca
; CHECK-NOT: addrspacecast
; CHECK: phi ptr addrspace(2) [ @a, %entry ], [ @b, %then ]
; CHECK-NOT: addrspacecast
; CHECK: ret void

target triple = "tpc"

define void @main(i1 %c) {
entry:
  %a = alloca <64 x float>, align 256
  %b = alloca <64 x float>, align 256
  store <64 x float> zeroinitializer, ptr %a, align 256
  store <64 x float> splat (float 1.0), ptr %b, align 256
  br i1 %c, label %then, label %join

then:
  br label %join

join:
  %p = phi ptr [ %a, %entry ], [ %b, %then ]
  %v = load <64 x float>, ptr %p, align 256
  call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> zeroinitializer, i8 0, <64 x float> %v, i32 0, i1 true, i1 false)
  ret void
}

declare void @llvm.tpc.st.tnsr.v64f32(<5 x i32>, i8, <64 x float>, i32, i1, i1)
