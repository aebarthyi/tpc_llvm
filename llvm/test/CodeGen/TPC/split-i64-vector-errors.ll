; Operations on a vector of 32 longs other than those TPCSplitI64 retypes
; (see split-i64-vectors.ll) are errors, reported once each: Habana's
; compiler cannot select them either.

; RUN: not llc -march=tpc -mcpu=gaudi2 -O0 %s -o /dev/null 2>&1 | FileCheck %s
; RUN: not llc -march=tpc -mcpu=gaudi2 -O2 %s -o /dev/null 2>&1 | FileCheck %s

; CHECK: error: {{.*}}The 64-bit integer vector operation 'add' is not supported on this target
; CHECK: error: {{.*}}The 64-bit integer vector operation 'icmp' is not supported on this target
; CHECK: error: {{.*}}The 64-bit integer vector operation 'extractelement' is not supported on this target
; CHECK: error: {{.*}}A 64-bit integer vector constant with different elements is not supported on this target
; CHECK-NOT: error:

target triple = "tpc"

@out = external addrspace(1) global i64, align 4
@mask = external addrspace(1) global i32, align 4

define void @main(ptr addrspace(2) %p, i32 %k) #0 {
  %a = load <32 x i64>, ptr addrspace(2) %p, align 256
  %s = add <32 x i64> %a, %a
  %c = icmp ult <32 x i64> %s, %a
  %m = bitcast <32 x i1> %c to i32
  %e = extractelement <32 x i64> %s, i32 %k
  store i64 %e, ptr addrspace(1) @out, align 4
  store <32 x i64> <i64 1, i64 2, i64 3, i64 4, i64 5, i64 6, i64 7, i64 8, i64 9, i64 10, i64 11, i64 12, i64 13, i64 14, i64 15, i64 16, i64 17, i64 18, i64 19, i64 20, i64 21, i64 22, i64 23, i64 24, i64 25, i64 26, i64 27, i64 28, i64 29, i64 30, i64 31, i64 32>, ptr addrspace(2) %p, align 256
  store i32 %m, ptr addrspace(1) @mask, align 4
  ret void
}

attributes #0 = { "tpc-kernel"="true" }
