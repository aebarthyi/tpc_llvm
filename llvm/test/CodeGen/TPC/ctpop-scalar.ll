; RUN: llc -mtriple=tpc -mcpu=gaudi2 %s -o - | FileCheck %s

; A scalar population count whose result is used at its own width. Instcombine
; turns s_u32_popcnt(x, SW_COUNT_ONES), an 8-bit result used as an int, into
; an i32 llvm.ctpop: only ctpop truncated to i8 could be selected, so this was
; "Cannot select: i32 = ctpop" (Gaudium's qsa_gather_gaudi2.c). popcnt fills
; the whole register (popcnt.i32 of 0xffffffff gives 0x20), as Habana's
; compiler relies on. Habana's compiler cannot select the i16 one.

; CHECK-LABEL: ctpop32:
; CHECK: popcnt.i32 set=1 [[R:%S[0-9]+]], %S{{[0-9]+}}
; CHECK: st_g {{.*}}[[R]]
define void @ctpop32(i32 %x) #0 {
  %p = tail call i32 @llvm.ctpop.i32(i32 %x)
  %a = tail call ptr addrspace(3) @llvm.tpc.gen.addr(<5 x i32> zeroinitializer, i8 0, i32 0, ptr addrspace(3) undef, i1 true, i1 false)
  tail call void @llvm.tpc.st.g.i32(ptr addrspace(3) %a, i32 %p, i32 0, i1 true, i1 false)
  ret void
}

; CHECK-LABEL: ctpop16:
; CHECK: popcnt.i16 set=1 %S{{[0-9]+}}, %S{{[0-9]+}}
define void @ctpop16(i32 %x) #0 {
  %h = trunc i32 %x to i16
  %p = tail call i16 @llvm.ctpop.i16(i16 %h)
  %w = zext i16 %p to i32
  %a = tail call ptr addrspace(3) @llvm.tpc.gen.addr(<5 x i32> zeroinitializer, i8 0, i32 0, ptr addrspace(3) undef, i1 true, i1 false)
  tail call void @llvm.tpc.st.g.i32(ptr addrspace(3) %a, i32 %w, i32 0, i1 true, i1 false)
  ret void
}

declare i32 @llvm.ctpop.i32(i32)
declare i16 @llvm.ctpop.i16(i16)
declare ptr addrspace(3) @llvm.tpc.gen.addr(<5 x i32>, i8, i32, ptr addrspace(3), i1, i1)
declare void @llvm.tpc.st.g.i32(ptr addrspace(3), i32, i32, i1, i1)

attributes #0 = { "target-cpu"="gaudi2" }
