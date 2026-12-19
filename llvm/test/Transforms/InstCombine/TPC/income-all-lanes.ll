; RUN: opt -passes=instcombine -mtriple=tpc -mcpu=gaudi2 -S %s | FileCheck %s

; SHUFFLE keeps its income only in lanes whose control byte has bit 7 clear,
; MOV_DUAL_GROUP ALL only in bytes and groups it does not write. When every
; lane is active and written, the income becomes poison
; (TPCTTIImpl::instCombineIntrinsic), so no copy of a live value is made for
; it.

target triple = "tpc"

declare <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16>, <256 x i8>, i8, i32, <128 x i16>, i1, i1)
declare <128 x i16> @llvm.tpc.mov.dual.group.all.v128i16.i1(<128 x i16>, i32, i32, i32, <128 x i16>, i1, i1)

; A splat control: lane 2 of each dual group into every lane.
; CHECK-LABEL: @splat(
; CHECK: call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> splat (i8 -126), i8 7, i32 0, <128 x i16> poison, i1 true, i1 false)
define <128 x i16> @splat(<128 x i16> %x) {
  %r = call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> splat (i8 -126), i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
  %s = add <128 x i16> %r, %x
  ret <128 x i16> %s
}

; A control computed as tpc-mx.c computes it: ((v << 8) + v) | 0x8080.
; CHECK-LABEL: @computed(
; CHECK: call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> poison, i1 true, i1 false)
define <128 x i16> @computed(<128 x i16> %x, <128 x i16> %s) {
  %lo = and <128 x i16> %s, splat (i16 15)
  %g = and <128 x i16> %s, splat (i16 16)
  %g2 = shl <128 x i16> %g, splat (i16 1)
  %v = or <128 x i16> %lo, %g2
  %h = shl <128 x i16> %v, splat (i16 8)
  %w = add <128 x i16> %h, %v
  %w2 = or <128 x i16> %w, splat (i16 -32640)
  %c = bitcast <128 x i16> %w2 to <256 x i8>
  %r = call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
  %s2 = add <128 x i16> %r, %x
  ret <128 x i16> %s2
}

; Unknown control: some lanes may keep the income.
; CHECK-LABEL: @unknown(
; CHECK: call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
define <128 x i16> @unknown(<128 x i16> %x, <256 x i8> %c) {
  %r = call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
  ret <128 x i16> %r
}

; Bit 7 known only in the low byte of each element: left as it is.
; CHECK-LABEL: @low_byte_only(
; CHECK: call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
define <128 x i16> @low_byte_only(<128 x i16> %x, <128 x i16> %s) {
  %o = or <128 x i16> %s, splat (i16 128)
  %c = bitcast <128 x i16> %o to <256 x i8>
  %r = call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> %c, i8 7, i32 0, <128 x i16> %x, i1 true, i1 false)
  ret <128 x i16> %r
}

; A predicate that may switch lanes off: the income stays.
; CHECK-LABEL: @predicated(
; CHECK: call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> splat (i8 -126), i8 7, i32 0, <128 x i16> %x, i1 %p, i1 false)
define <128 x i16> @predicated(<128 x i16> %x, i1 %p) {
  %r = call <128 x i16> @llvm.tpc.shuffle.v128i16.i1(<128 x i16> %x, <256 x i8> splat (i8 -126), i8 7, i32 0, <128 x i16> %x, i1 %p, i1 false)
  ret <128 x i16> %r
}

; Dual groups swapped pairwise, every byte and group written (MkWrA(3, 3, 3,
; 3) = 0xff0000).
; CHECK-LABEL: @mov_dg_all(
; CHECK: call <128 x i16> @llvm.tpc.mov.dual.group.all.v128i16.i1(<128 x i16> %x, i32 -1, i32 177, i32 16711680, <128 x i16> poison, i1 true, i1 false)
define <128 x i16> @mov_dg_all(<128 x i16> %x) {
  %r = call <128 x i16> @llvm.tpc.mov.dual.group.all.v128i16.i1(<128 x i16> %x, i32 -1, i32 177, i32 16711680, <128 x i16> %x, i1 true, i1 false)
  %s = add <128 x i16> %r, %x
  ret <128 x i16> %s
}

; Dual group 3 not written (MkWrA(3, 3, 3, 0)): the income stays.
; CHECK-LABEL: @mov_dg_partial(
; CHECK: call <128 x i16> @llvm.tpc.mov.dual.group.all.v128i16.i1(<128 x i16> %x, i32 -1, i32 177, i32 4128768, <128 x i16> %x, i1 true, i1 false)
define <128 x i16> @mov_dg_partial(<128 x i16> %x) {
  %r = call <128 x i16> @llvm.tpc.mov.dual.group.all.v128i16.i1(<128 x i16> %x, i32 -1, i32 177, i32 4128768, <128 x i16> %x, i1 true, i1 false)
  ret <128 x i16> %r
}
