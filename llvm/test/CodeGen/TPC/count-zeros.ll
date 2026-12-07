; RUN: llc -mtriple=tpc -mcpu=gaudi2 -O2 %s -o - | FileCheck %s

; llvm.ctlz and llvm.cttz are find_first of a one from the top or the bottom.
; It gives 255 for an input of zero, which a min makes the width; the min is not
; needed when zero is poison, and no branch goes around them. The scalar cttz
; had no pattern at all and the i8 ctlz looked for a zero from the bottom; the
; vector ones were exchanged.

; CHECK-LABEL: lz32:
; CHECK:     find_first.i32 set=1 start_msb [[R:%S[0-9]+]], %S0
; CHECK:     min.u32 {{.*}}[[R]], 0x20
define void @lz32(i32 %x, ptr addrspace(1) %p) {
  %r = call i32 @llvm.ctlz.i32(i32 %x, i1 false)
  store i32 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: tz32:
; CHECK:     find_first.i32 set=1 start_lsb [[R:%S[0-9]+]], %S0
; CHECK:     min.u32 {{.*}}[[R]], 0x20
define void @tz32(i32 %x, ptr addrspace(1) %p) {
  %r = call i32 @llvm.cttz.i32(i32 %x, i1 false)
  store i32 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: lz32_poison:
; CHECK:     find_first.i32 set=1 start_msb
; CHECK-NOT: min.
define void @lz32_poison(i32 %x, ptr addrspace(1) %p) {
  %r = call i32 @llvm.ctlz.i32(i32 %x, i1 true)
  store i32 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: tz32_poison:
; CHECK:     find_first.i32 set=1 start_lsb
; CHECK-NOT: min.
define void @tz32_poison(i32 %x, ptr addrspace(1) %p) {
  %r = call i32 @llvm.cttz.i32(i32 %x, i1 true)
  store i32 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: lz16:
; CHECK:     find_first.i16 set=1 start_msb
; CHECK:     min.u16 {{.*}}, 0x10
define void @lz16(i16 %x, ptr addrspace(1) %p) {
  %r = call i16 @llvm.ctlz.i16(i16 %x, i1 false)
  store i16 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: tz8:
; CHECK:     find_first.i8 set=1 start_lsb
; CHECK:     min.u8 {{.*}}, 0x8
define void @tz8(i8 %x, ptr addrspace(1) %p) {
  %r = call i8 @llvm.cttz.i8(i8 %x, i1 false)
  store i8 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: lz8:
; CHECK:     find_first.i8 set=1 start_msb
; CHECK:     min.u8 {{.*}}, 0x8
define void @lz8(i8 %x, ptr addrspace(1) %p) {
  %r = call i8 @llvm.ctlz.i8(i8 %x, i1 false)
  store i8 %r, ptr addrspace(1) %p
  ret void
}

; CHECK-LABEL: vlz8:
; CHECK:     find_first.i8 set=1 start_msb [[V:%V[0-9]+]], %V{{[0-9]+}}
; CHECK:     min.u8 {{.*}}[[V]], 0x8
define void @vlz8(ptr addrspace(2) %p) {
  %x = load <256 x i8>, ptr addrspace(2) %p
  %r = call <256 x i8> @llvm.ctlz.v256i8(<256 x i8> %x, i1 false)
  store <256 x i8> %r, ptr addrspace(2) %p
  ret void
}

; CHECK-LABEL: vtz8:
; CHECK:     find_first.i8 set=1 start_lsb [[V:%V[0-9]+]], %V{{[0-9]+}}
; CHECK:     min.u8 {{.*}}[[V]], 0x8
define void @vtz8(ptr addrspace(2) %p) {
  %x = load <256 x i8>, ptr addrspace(2) %p
  %r = call <256 x i8> @llvm.cttz.v256i8(<256 x i8> %x, i1 false)
  store <256 x i8> %r, ptr addrspace(2) %p
  ret void
}
