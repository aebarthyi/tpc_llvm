; RUN: llc -march=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s

; A compare whose operands have the same sign gives the same result signed.
; instcombine makes loop tests unsigned (samesign) once their operands are
; known not to be negative, as the index space offset is; selected signed, the
; machine loop passes still know the loop's counter (ga_clamp kept its
; unrolling).

; CHECK-LABEL: same_sign:
; CHECK: cmp_less.i32 {{%SP[0-9]+}}, %S0, %S1
define void @same_sign(i32 %a, i32 %b) {
  %c = icmp samesign ult i32 %a, %b
  %r = zext i1 %c to i32
  store i32 %r, ptr addrspace(1) null
  ret void
}

; CHECK-LABEL: same_sign_ge:
; CHECK: cmp_geq.i32 {{%SP[0-9]+}}, %S0, %S1
define void @same_sign_ge(i32 %a, i32 %b) {
  %c = icmp samesign uge i32 %a, %b
  %r = zext i1 %c to i32
  store i32 %r, ptr addrspace(1) null
  ret void
}

; Without samesign the compare stays unsigned.
; CHECK-LABEL: unsigned:
; CHECK: cmp_less.u32 {{%SP[0-9]+}}, %S0, %S1
define void @unsigned(i32 %a, i32 %b) {
  %c = icmp ult i32 %a, %b
  %r = zext i1 %c to i32
  store i32 %r, ptr addrspace(1) null
  ret void
}
