; RUN: llc -march=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s

; A load from local memory that a condition guards may read outside the memory
; when the condition fails. When the unbranch pass replaces the branch by
; predicates, such a load is done under the condition's predicate, as Habana's
; compiler does; one that has no predicated form (a byte) keeps its branch.
; Done unconditionally, gdn_prept's PAR[r] for r <= 0 stopped the simulator
; ("Wrong SLM address").

; CHECK-LABEL: vector_guarded:
; CHECK: cmp_less.i32 [[P:%SP[0-9]+]], %S0, 0x10
; CHECK: ld_l_v {{%V[0-9]+}}, {{%S[0-9]+}}, [[P]]
; CHECK: mov {{%V[0-9]+}}, {{%V[0-9]+}}, ![[P]]
define void @vector_guarded(i32 %i) {
entry:
  %a = load <64 x float>, ptr addrspace(2) inttoptr (i32 4096 to ptr addrspace(2)), align 256
  %c = icmp slt i32 %i, 16
  br i1 %c, label %then, label %end
then:
  %p = getelementptr inbounds <64 x float>, ptr addrspace(2) null, i32 %i
  %x = load <64 x float>, ptr addrspace(2) %p, align 256
  %y = fmul <64 x float> %x, %a
  br label %end
end:
  %r = phi <64 x float> [ %y, %then ], [ %a, %entry ]
  store <64 x float> %r, ptr addrspace(2) null, align 256
  ret void
}

; CHECK-LABEL: scalar_guarded:
; CHECK: cmp_grt.i32 [[P:%SP[0-9]+]], %S0, 0x0
; CHECK: ld_l {{%S[0-9]+}}, {{%S[0-9]+}}, [[P]]
define void @scalar_guarded(i32 %i, i32 %a) {
entry:
  %c = icmp sgt i32 %i, 0
  br i1 %c, label %then, label %end
then:
  %p = getelementptr inbounds i32, ptr addrspace(1) null, i32 %i
  %x = load i32, ptr addrspace(1) %p, align 4
  br label %end
end:
  %r = phi i32 [ %x, %then ], [ %a, %entry ]
  store i32 %r, ptr addrspace(1) null, align 4
  ret void
}

; The load on the side the condition skips: the predicate inverted.
; CHECK-LABEL: scalar_else_side:
; CHECK: cmp_less.i32 [[P:%SP[0-9]+]], %S0, 0x1
; CHECK: ld_l {{%S[0-9]+}}, {{%S[0-9]+}}, ![[P]]
define void @scalar_else_side(i32 %i) {
entry:
  %c = icmp slt i32 %i, 1
  br i1 %c, label %then, label %else
then:
  %s = add i32 %i, -1
  br label %end
else:
  %p = getelementptr inbounds i32, ptr addrspace(1) null, i32 %i
  %x = load i32, ptr addrspace(1) %p, align 4
  br label %end
end:
  %r = phi i32 [ %s, %then ], [ %x, %else ]
  store i32 %r, ptr addrspace(1) null, align 4
  ret void
}

; CHECK-LABEL: byte_guarded:
; CHECK: jmpr
; CHECK: ld_l {{%S[0-9]+}}, {{%S[0-9]+}}{{$}}
define void @byte_guarded(i32 %i, i8 %a) {
entry:
  %c = icmp sgt i32 %i, 0
  br i1 %c, label %then, label %end
then:
  %p = getelementptr inbounds i8, ptr addrspace(1) null, i32 %i
  %x = load i8, ptr addrspace(1) %p, align 1
  br label %end
end:
  %r = phi i8 [ %x, %then ], [ %a, %entry ]
  store i8 %r, ptr addrspace(1) null, align 4
  ret void
}
