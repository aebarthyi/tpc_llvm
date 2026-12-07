; RUN: opt -mtriple=tpc -mcpu=gaudi2 -passes=globalizer -S %s -o - | FileCheck --check-prefix=GLOB %s
; RUN: opt -mtriple=tpc -mcpu=gaudi2 -passes=globalizer,glbresolver -S %s -o - | llc -mtriple=tpc -mcpu=gaudi2 -O2 -stop-after=finalize-isel -o %t
; RUN: FileCheck --check-prefix=DOWN1 %s < %t
; RUN: FileCheck --check-prefix=DOWN2 %s < %t
; RUN: FileCheck --check-prefix=UP1 %s < %t
; RUN: FileCheck --check-prefix=UP2 %s < %t

; A memmove within an array in local memory, by one vector: down in x (at 0), up
; in y (at 1024). The Globalizer gives it the operands' new address space, as it
; does a memcpy; it stopped at an unreachable, which a release build ran past.

; GLOB: call void @llvm.memmove.p2.p2.i32(ptr addrspace(2) align 256 @x, ptr addrspace(2) align 256 %{{.*}}, i32 768, i1 false)
; GLOB: call void @llvm.memmove.p2.p2.i32(ptr addrspace(2) align 256 %{{.*}}, ptr addrspace(2) align 256 @y, i32 768, i1 false)

; Each vector is read before the store that overwrites it.
; DOWN1-NOT: ST_L_Vivp 256,
; DOWN1:     LD_L_Vvip 256,
; DOWN1:     ST_L_Vivp 256,
; DOWN2-NOT: ST_L_Vivp 512,
; DOWN2:     LD_L_Vvip 512,
; DOWN2:     ST_L_Vivp 512,
; UP1-NOT:   ST_L_Vivp 1280,
; UP1:       LD_L_Vvip 1280,
; UP1:       ST_L_Vivp 1280,
; UP2-NOT:   ST_L_Vivp 1536,
; UP2:       LD_L_Vvip 1536,
; UP2:       ST_L_Vivp 1536,

define void @main(i32 %k) {
  %x = alloca [4 x <64 x float>], align 256
  %y = alloca [4 x <64 x float>], align 256
  %x1 = getelementptr inbounds i8, ptr %x, i32 256
  call void @llvm.memmove.p0.p0.i32(ptr align 256 %x, ptr align 256 %x1, i32 768, i1 false)
  %y1 = getelementptr inbounds i8, ptr %y, i32 256
  call void @llvm.memmove.p0.p0.i32(ptr align 256 %y1, ptr align 256 %y, i32 768, i1 false)
  %p = getelementptr inbounds [4 x <64 x float>], ptr %x, i32 0, i32 %k
  %v = load volatile <64 x float>, ptr %p, align 256
  %q = getelementptr inbounds [4 x <64 x float>], ptr %y, i32 0, i32 %k
  %w = load volatile <64 x float>, ptr %q, align 256
  ret void
}
