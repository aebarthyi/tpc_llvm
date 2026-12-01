; Operations on a 64-bit integer that TPCSplitI64 does not split are errors,
; reported once each, where Habana's compiler crashes (division by a constant
; that is not a power of 2, conversions to and from floating point).

; RUN: not llc -march=tpc -mcpu=gaudi2 -O2 %s -o /dev/null 2>&1 | FileCheck %s
; RUN: not llc -march=tpc -mcpu=gaudi2 -O0 %s -o /dev/null 2>&1 | FileCheck %s

; CHECK: error: {{.*}}Division of a 64-bit integer by a constant that is not a power of 2 is not supported on this target
; CHECK-NOT: 'sdiv'
; CHECK: error: {{.*}}Remainder of a 64-bit integer by a variable is not supported on this target
; CHECK: error: {{.*}}Conversion between a 64-bit integer and a floating-point type is not supported on this target
; CHECK: error: {{.*}}Conversion between a 64-bit integer and a floating-point type is not supported on this target
; CHECK-NOT: error:

target triple = "tpc"

@p = external addrspace(1) global i64, align 4
@f = external addrspace(1) global float, align 4

define void @main(i64 %x, i64 %y, float %g) #0 {
  %d = sdiv i64 %x, 3
  %r = urem i64 %d, %y
  %c = sitofp i64 %r to float
  store float %c, ptr addrspace(1) @f, align 4
  %i = fptoui float %g to i64
  store i64 %i, ptr addrspace(1) @p, align 4
  ret void
}

attributes #0 = { "tpc-kernel"="true" }
