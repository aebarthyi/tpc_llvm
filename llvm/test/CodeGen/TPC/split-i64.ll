; TPCSplitI64 rewrites every scalar i64 (long) value into two i32 halves
; before instruction selection: i64 is legal only as a global address
; (ADRF), so its arithmetic could not be selected. The IR after the pass, at
; -O0, for gaudi2 (CARRY and BORROW switches), greco (CARRY) and gaudi
; (neither; Habana's compiler uses compares there, as the pass does).

; RUN: llc -march=tpc -mcpu=gaudi2 -O0 -stop-after=tpc-split-i64 %s -o - | FileCheck %s --check-prefixes=CHECK,GEN4
; RUN: llc -march=tpc -mcpu=greco -O0 -stop-after=tpc-split-i64 %s -o - | FileCheck %s --check-prefixes=CHECK,GEN3,GEN23
; RUN: llc -march=tpc -mcpu=gaudi -O0 -stop-after=tpc-split-i64 %s -o - | FileCheck %s --check-prefixes=CHECK,GEN2,GEN23

target triple = "tpc"

@p = external addrspace(1) global i64, align 4
@q = external addrspace(1) global i32, align 4

; Add and sub: one tpc_carry_pair each where the switches exist (CARRY from
; greco on, BORROW from gaudi2 on, as in Habana's compiler), else an unsigned
; compare gives the carry. The low halves are UINT32 (3), the high INT32 (2).
; CHECK-LABEL: define void @add_sub(
; CHECK:      %x.lo = load i32, ptr addrspace(1) %a, align 4
; CHECK-NEXT: %x.hi = load i32, ptr addrspace(1) %{{[0-9]+}}, align 4
; GEN4:       call { i32, i32 } @llvm.tpc.carry.pair{{.*}}(i32 0, i32 %x.lo, i32 %y.lo, i8 3, i32 0, {{.*}}, i32 %x.hi, i32 %y.hi, i8 2, i32 2,
; GEN4:       call { i32, i32 } @llvm.tpc.carry.pair{{.*}}(i32 3, i32 %x.lo, i32 %y.lo, i8 3, i32 0, {{.*}}, i32 %x.hi, i32 %y.hi, i8 2, i32 8,
; GEN3:       call { i32, i32 } @llvm.tpc.carry.pair{{.*}}(i32 0, i32 %x.lo, i32 %y.lo, i8 3, i32 0, {{.*}}, i32 %x.hi, i32 %y.hi, i8 2, i32 2,
; GEN2:       [[LO:%[0-9]+]] = add i32 %x.lo, %y.lo
; GEN2-NEXT:  [[C:%[0-9]+]] = icmp ult i32 [[LO]], %x.lo
; GEN2-NEXT:  [[CZ:%[0-9]+]] = zext i1 [[C]] to i32
; GEN2-NEXT:  [[H:%[0-9]+]] = add i32 %x.hi, %y.hi
; GEN2-NEXT:  add i32 [[H]], [[CZ]]
; GEN23:      sub i32 %x.lo, %y.lo
; GEN23-NEXT: [[B:%[0-9]+]] = icmp ult i32 %x.lo, %y.lo
; GEN23-NEXT: [[BZ:%[0-9]+]] = zext i1 [[B]] to i32
; GEN23-NEXT: [[H:%[0-9]+]] = sub i32 %x.hi, %y.hi
; GEN23-NEXT: sub i32 [[H]], [[BZ]]
; CHECK:      store i32 {{.*}}, ptr addrspace(1) %a, align 4
; CHECK-NEXT: store i32
; CHECK-NEXT: ret void
define void @add_sub(ptr addrspace(1) %a, ptr addrspace(1) %b) {
  %x = load i64, ptr addrspace(1) %a, align 4
  %y = load i64, ptr addrspace(1) %b, align 4
  %add = add i64 %x, %y
  %sub = sub i64 %x, %y
  %r = xor i64 %add, %sub
  store i64 %r, ptr addrspace(1) %a, align 4
  ret void
}

; Mul: the low product, its upper 32 bits (MUL UPPER32: INT32 for two
; sign-extended values, else UINT32), and the cross products.
; CHECK-LABEL: define void @mul(i32 %u, i32 %v, i32 %w.lo, i32 %w.hi)
; CHECK-NEXT: [[L1:%[0-9]+]] = mul i32 %u, %v
; CHECK-NEXT: [[H1:%.*]] = call i32 @llvm.tpc.mul.i32.i32.i32.i1(i32 %u, i32 %v, i8 2, i32 4,
; CHECK-NEXT: [[L2:%[0-9]+]] = mul i32 [[L1]], %u
; CHECK-NEXT: [[U2:%.*]] = call i32 @llvm.tpc.mul.i32.i32.i32.i1(i32 [[L1]], i32 %u, i8 3, i32 4,
; CHECK-NEXT: [[X2:%[0-9]+]] = mul i32 [[H1]], %u
; CHECK-NEXT: [[H2:%[0-9]+]] = add i32 [[U2]], [[X2]]
; CHECK-NEXT: [[L3:%[0-9]+]] = mul i32 [[L2]], %w.lo
; CHECK-NEXT: [[U3:%.*]] = call i32 @llvm.tpc.mul.i32.i32.i32.i1(i32 [[L2]], i32 %w.lo, i8 3, i32 4,
; CHECK-NEXT: [[A:%[0-9]+]] = mul i32 [[L2]], %w.hi
; CHECK-NEXT: [[B:%[0-9]+]] = add i32 [[U3]], [[A]]
; CHECK-NEXT: [[C:%[0-9]+]] = mul i32 [[H2]], %w.lo
; CHECK-NEXT: [[H3:%[0-9]+]] = add i32 [[B]], [[C]]
; CHECK-NEXT: store i32 [[L3]], ptr addrspace(1) @p, align 4
; CHECK-NEXT: store i32 [[H3]], ptr addrspace(1) getelementptr inbounds (i8, ptr addrspace(1) @p, i32 4), align 4
define void @mul(i32 %u, i32 %v, i64 %w) {
  %x = sext i32 %u to i64
  %y = sext i32 %v to i64
  %m = mul i64 %x, %y
  %z = zext i32 %u to i64
  %m2 = mul i64 %m, %z
  %m3 = mul i64 %m2, %w
  store i64 %m3, ptr addrspace(1) @p, align 4
  ret void
}

; Shifts by a variable amount N: both cases and a select on N > 31. The bits
; that cross between halves are shifted by 1, then by 31 - N (N xor 31), so
; that N = 0 shifts by no more than 31 (Habana's compiler shifts by 32 - N,
; and x << 0 gets x.hi | x.lo as its high word). By a constant: per half.
; CHECK-LABEL: define void @shifts(i32 %x.lo, i32 %x.hi, i32 %n)
; CHECK-NEXT: [[BIG:%.*]] = icmp ugt i32 %n, 31
; CHECK-NEXT: [[CR:%[0-9]+]] = xor i32 %n, 31
; CHECK-NEXT: [[M32:%[0-9]+]] = add i32 %n, -32
; CHECK-NEXT: [[LS:%[0-9]+]] = shl i32 %x.lo, %n
; CHECK-NEXT: [[HS:%[0-9]+]] = shl i32 %x.hi, %n
; CHECK-NEXT: [[ONE:%[0-9]+]] = lshr i32 %x.lo, 1
; CHECK-NEXT: [[X:%[0-9]+]] = lshr i32 [[ONE]], [[CR]]
; CHECK-NEXT: [[HSM:%[0-9]+]] = or i32 [[HS]], [[X]]
; CHECK-NEXT: [[HB:%[0-9]+]] = shl i32 %x.lo, [[M32]]
; CHECK-NEXT: select i1 [[BIG]], i32 0, i32 [[LS]]
; CHECK-NEXT: select i1 [[BIG]], i32 [[HB]], i32 [[HSM]]
; CHECK:      [[BIG:%.*]] = icmp ugt i32 %n, 31
; CHECK:      lshr i32 %x.lo, %n
; CHECK-NEXT: shl i32 %x.hi, 1
; CHECK:      [[BIG:%.*]] = icmp ugt i32 %n, 31
; CHECK:      ashr i32 %x.hi, %n
; CHECK-NEXT: ashr i32 %x.hi, %{{[0-9]+}}
; CHECK-NEXT: [[SIGN:%[0-9]+]] = ashr i32 %x.hi, 31
; CHECK-NEXT: select i1 [[BIG]]
; CHECK-NEXT: select i1 [[BIG]], i32 [[SIGN]],
; CHECK-NEXT: shl i32 %x.lo, 7
; CHECK-NEXT: shl i32 %x.hi, 7
; CHECK-NEXT: lshr i32 %x.lo, 25
; CHECK-NEXT: or i32
; CHECK-NEXT: ashr i32 %x.hi, 31
; CHECK-NEXT: ashr i32 %x.hi, 8
define void @shifts(i64 %x, i32 %n) {
  %amt = zext i32 %n to i64
  %shl = shl i64 %x, %amt
  %lshr = lshr i64 %x, %amt
  %ashr = ashr i64 %x, %amt
  %c1 = shl i64 %x, 7
  %c2 = lshr i64 %x, 32
  %c3 = ashr i64 %x, 40
  %r1 = xor i64 %shl, %lshr
  %r2 = xor i64 %ashr, %c1
  %r3 = xor i64 %c2, %c3
  %r4 = xor i64 %r1, %r2
  %r = xor i64 %r3, %r4
  store i64 %r, ptr addrspace(1) @p, align 4
  ret void
}

; Compares: eq as an or of two xors; ordered ones on the high halves, the low
; halves (unsigned) when those are equal; the sign alone for x < 0; one i32
; compare for two values sign-extended from 32 bits.
; CHECK-LABEL: define void @compares(
; CHECK-NEXT: [[A:%[0-9]+]] = xor i32 %x.lo, %y.lo
; CHECK-NEXT: [[B:%[0-9]+]] = xor i32 %x.hi, %y.hi
; CHECK-NEXT: [[O:%[0-9]+]] = or i32 [[A]], [[B]]
; CHECK-NEXT: icmp eq i32 [[O]], 0
; CHECK-NEXT: [[E:%[0-9]+]] = icmp eq i32 %x.hi, %y.hi
; CHECK-NEXT: [[H:%[0-9]+]] = icmp ult i32 %x.hi, %y.hi
; CHECK-NEXT: [[L:%[0-9]+]] = icmp ult i32 %x.lo, %y.lo
; CHECK-NEXT: select i1 [[E]], i1 [[L]], i1 [[H]]
; CHECK-NEXT: [[E:%[0-9]+]] = icmp eq i32 %x.hi, %y.hi
; CHECK-NEXT: [[H:%[0-9]+]] = icmp slt i32 %x.hi, %y.hi
; CHECK-NEXT: [[L:%[0-9]+]] = icmp ule i32 %x.lo, %y.lo
; CHECK-NEXT: select i1 [[E]], i1 [[L]], i1 [[H]]
; CHECK-NEXT: icmp slt i32 %x.hi, 0
; CHECK-NEXT: icmp sgt i32 %u, 5
define void @compares(i64 %x, i64 %y, i32 %u) {
  %eq = icmp eq i64 %x, %y
  %ult = icmp ult i64 %x, %y
  %sle = icmp sle i64 %x, %y
  %neg = icmp slt i64 %x, 0
  %sx = sext i32 %u to i64
  %sgt = icmp sgt i64 %sx, 5
  %a = and i1 %eq, %ult
  %b = and i1 %sle, %neg
  %c = and i1 %a, %b
  %d = and i1 %c, %sgt
  %r = zext i1 %d to i32
  store i32 %r, ptr addrspace(1) @q, align 4
  ret void
}

; A loop-carried long: two phis. A switch on a long: one on the number of
; the case taken. The case 1 << 40 on a value computed in the loop was
; folded to false while the phis had no incoming values yet.
; CHECK-LABEL: define void @phi_switch(i32 %x.lo, i32 %x.hi, i32 %n)
; CHECK:      %acc.lo = phi i32 [ %x.lo, %entry ], [ [[LO:%[0-9]+]], %loop ]
; CHECK-NEXT: %acc.hi = phi i32 [ %x.hi, %entry ], [ [[HI:%[0-9]+]], %loop ]
; CHECK-NEXT: [[LO]] = mul i32 %acc.lo, 3
; CHECK-NEXT: [[MH:%.*]] = call i32 @llvm.tpc.mul.i32.i32.i32.i1(i32 %acc.lo, i32 3, i8 3, i32 4,
; CHECK-NEXT: [[X:%[0-9]+]] = mul i32 %acc.hi, 3
; CHECK-NEXT: [[HI]] = add i32 [[MH]], [[X]]
; CHECK:      exit:
; CHECK-NEXT: [[A:%[0-9]+]] = xor i32 [[LO]], -1
; CHECK-NEXT: [[B:%[0-9]+]] = xor i32 [[HI]], -1
; CHECK-NEXT: [[O:%[0-9]+]] = or i32 [[A]], [[B]]
; CHECK-NEXT: [[C1:%[0-9]+]] = icmp eq i32 [[O]], 0
; CHECK-NEXT: [[S1:%[0-9]+]] = select i1 [[C1]], i32 1, i32 0
; CHECK-NEXT: [[B:%[0-9]+]] = xor i32 [[HI]], 256
; CHECK-NEXT: [[O:%[0-9]+]] = or i32 [[LO]], [[B]]
; CHECK-NEXT: [[C2:%[0-9]+]] = icmp eq i32 [[O]], 0
; CHECK-NEXT: [[S2:%[0-9]+]] = select i1 [[C2]], i32 2, i32 [[S1]]
; CHECK-NEXT: switch i32 [[S2]], label %other [
; CHECK-NEXT:   i32 1, label %one
; CHECK-NEXT:   i32 2, label %two
; CHECK:      other:
; CHECK-NEXT: store i32 [[LO]], ptr addrspace(1) @q, align 4
define void @phi_switch(i64 %x, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %acc = phi i64 [ %x, %entry ], [ %acc.next, %loop ]
  %acc.next = mul i64 %acc, 3
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop
exit:
  switch i64 %acc.next, label %other [
    i64 -1, label %one
    i64 1099511627776, label %two
  ]
one:
  store i32 1, ptr addrspace(1) @q, align 4
  ret void
two:
  store i32 2, ptr addrspace(1) @q, align 4
  ret void
other:
  %t = trunc i64 %acc.next to i32
  store i32 %t, ptr addrspace(1) @q, align 4
  ret void
}

; Division and remainder by a power of 2: shifts, and for signed values a
; bias of 2^k - 1 added to a negative dividend.
; CHECK-LABEL: define void @divrem(i32 %x.lo, i32 %x.hi)
; CHECK-NEXT: [[S:%[0-9]+]] = ashr i32 %x.hi, 31
; CHECK-NEXT: [[BIAS:%[0-9]+]] = lshr i32 [[S]], 30
; GEN4-NEXT:  call { i32, i32 } @llvm.tpc.carry.pair{{.*}}(i32 0, i32 %x.lo, i32 [[BIAS]], {{.*}}, i32 %x.hi, i32 0,
; CHECK:      lshr i32 %x.lo, 3
; CHECK-NEXT: shl i32 %x.hi, 29
define void @divrem(i64 %x) {
  %d = sdiv i64 %x, 4
  %r = srem i64 %x, 16
  %u = udiv i64 %x, 8
  %m = sdiv i64 %x, -2
  %s1 = add i64 %d, %r
  %s2 = add i64 %u, %m
  %s = xor i64 %s1, %s2
  store i64 %s, ptr addrspace(1) @p, align 4
  ret void
}

; ctpop, ctlz, cttz, bswap of the halves; smin and abs as compare and select;
; a rotate by a constant as shifts of the halves.
; CHECK-LABEL: define void @intrinsics(
; CHECK:      call i32 @llvm.ctpop.i32(i32
; CHECK-NEXT: call i32 @llvm.ctpop.i32(i32
; CHECK:      call i32 @llvm.ctlz.i32(i32 {{.*}}, i1 false)
; CHECK-NEXT: add i32 %{{[0-9]+}}, 32
; CHECK-NEXT: call i32 @llvm.ctlz.i32(i32 {{.*}}, i1 true)
; CHECK:      icmp eq i32 %y.lo, 0
; CHECK-NEXT: call i32 @llvm.cttz.i32(i32 %y.hi, i1 false)
; CHECK:      call i32 @llvm.bswap.i32(i32 %y.hi)
; CHECK-NEXT: call i32 @llvm.bswap.i32(i32 %y.lo)
; CHECK:      icmp slt i32 %y.hi, 0
; CHECK:      shl i32 %x.lo, 13
; CHECK-NEXT: shl i32 %x.hi, 13
; CHECK-NEXT: lshr i32 %x.lo, 19
; CHECK-NEXT: or i32
; CHECK-NEXT: lshr i32 %x.hi, 19
; CHECK-NOT:  i64
; CHECK:      ret void
define void @intrinsics(i64 %x, i64 %y) {
  %pop = call i64 @llvm.ctpop.i64(i64 %x)
  %clz = call i64 @llvm.ctlz.i64(i64 %x, i1 false)
  %ctz = call i64 @llvm.cttz.i64(i64 %y, i1 true)
  %bsw = call i64 @llvm.bswap.i64(i64 %y)
  %min = call i64 @llvm.smin.i64(i64 %x, i64 %y)
  %abs = call i64 @llvm.abs.i64(i64 %y, i1 false)
  %rot = call i64 @llvm.fshl.i64(i64 %x, i64 %x, i64 13)
  %a = add i64 %pop, %clz
  %b = add i64 %ctz, %bsw
  %c = add i64 %min, %abs
  %d = add i64 %a, %b
  %e = add i64 %c, %d
  %f = add i64 %e, %rot
  store i64 %f, ptr addrspace(1) @p, align 4
  ret void
}

; Casts to and from 32-bit pointers, a GEP index, sext and trunc, a bitcast
; to <2 x i32>.
; CHECK-LABEL: define void @casts(ptr addrspace(1) %ptr, i32 %x.lo, i32 %x.hi, i16 %h)
; CHECK-NEXT: [[P:%[0-9]+]] = ptrtoint ptr addrspace(1) %ptr to i32
; CHECK:      inttoptr i32 %{{[0-9]+}} to ptr addrspace(1)
; CHECK-NEXT: [[E:%[0-9]+]] = sext i16 %h to i32
; CHECK-NEXT: [[T:%[0-9]+]] = trunc i32 [[E]] to i8
; CHECK:      %g = getelementptr i32, ptr addrspace(1) %ptr, i32 %x.lo
; CHECK-NEXT: [[V:%[0-9]+]] = insertelement <2 x i32> poison, i32 %x.lo, i64 0
; CHECK-NEXT: insertelement <2 x i32> [[V]], i32 %x.hi, i64 1
define void @casts(ptr addrspace(1) %ptr, i64 %x, i16 %h) {
  %pi = ptrtoint ptr addrspace(1) %ptr to i64
  %s = add i64 %pi, %x
  %ip = inttoptr i64 %s to ptr addrspace(1)
  %e = sext i16 %h to i64
  %t = trunc i64 %e to i8
  store i8 %t, ptr addrspace(1) %ip, align 1
  %g = getelementptr i32, ptr addrspace(1) %ptr, i64 %x
  %v = bitcast i64 %x to <2 x i32>
  %v1 = extractelement <2 x i32> %v, i64 1
  store i32 %v1, ptr addrspace(1) %g, align 4
  ret void
}

; Saturating add and sub, and three-way compares, which InstCombine forms
; (`if (q != 0) q -= 1` becomes usub.sat): an operation, a compare, selects.
; CHECK-LABEL: define void @saturating(
; CHECK-NOT:  call {{.*}}@llvm.{{[us](add|sub)}}.sat
; CHECK-NOT:  call {{.*}}@llvm.{{[su]}}cmp
; CHECK:      select i1 %{{[0-9]+}}, i32 %{{[0-9]+}}, i32 0
; CHECK-NEXT: select i1 %{{[0-9]+}}, i32 %{{[0-9]+}}, i32 0
; CHECK:      select i1 %{{[0-9]+}}, i32 -1, i32 %{{[0-9]+}}
; CHECK-NEXT: select i1 %{{[0-9]+}}, i32 -1, i32 %{{[0-9]+}}
; CHECK:      select i1 %{{[0-9]+}}, i32 -2147483648, i32 2147483647
; CHECK:      %sc = select i1 %{{[0-9]+}}, i32 -1, i32 %{{[0-9]+}}
; CHECK:      %uc = select i1 %{{[0-9]+}}, i8 -1, i8 %{{[0-9]+}}
; CHECK:      ret void
define void @saturating(i64 %x, i64 %y) {
  %us = call i64 @llvm.usub.sat.i64(i64 %x, i64 1)
  %ua = call i64 @llvm.uadd.sat.i64(i64 %x, i64 %y)
  %ss = call i64 @llvm.ssub.sat.i64(i64 %x, i64 %y)
  %sa = call i64 @llvm.sadd.sat.i64(i64 %x, i64 %y)
  %sc = call i32 @llvm.scmp.i32.i64(i64 %x, i64 %y)
  %uc = call i8 @llvm.ucmp.i8.i64(i64 %x, i64 %y)
  %a = xor i64 %us, %ua
  %b = xor i64 %ss, %sa
  %c = xor i64 %a, %b
  store i64 %c, ptr addrspace(1) @p, align 4
  %u32 = sext i8 %uc to i32
  %s = add i32 %sc, %u32
  store i32 %s, ptr addrspace(1) @q, align 4
  ret void
}

declare i64 @llvm.ctpop.i64(i64)
declare i64 @llvm.ctlz.i64(i64, i1)
declare i64 @llvm.cttz.i64(i64, i1)
declare i64 @llvm.bswap.i64(i64)
declare i64 @llvm.smin.i64(i64, i64)
declare i64 @llvm.abs.i64(i64, i1)
declare i64 @llvm.fshl.i64(i64, i64, i64)
declare i64 @llvm.usub.sat.i64(i64, i64)
declare i64 @llvm.uadd.sat.i64(i64, i64)
declare i64 @llvm.ssub.sat.i64(i64, i64)
declare i64 @llvm.sadd.sat.i64(i64, i64)
declare i32 @llvm.scmp.i32.i64(i64, i64)
declare i8 @llvm.ucmp.i8.i64(i64, i64)

; A long argument takes two i32 arguments; the .tpc_metadata parameter
; count stays 3.
; CHECK-LABEL: define void @kernel(i32 %a, i32 %x.lo, i32 %x.hi, i32 %b) #
; GEN4-NEXT:  [[P:%.*]] = call { i32, i32 } @llvm.tpc.carry.pair{{.*}}(i32 0, i32 %x.lo, i32 %a,
; GEN4-NEXT:  [[L:%[0-9]+]] = extractvalue { i32, i32 } [[P]], 0
; GEN4-NEXT:  %u = add i32 [[L]], %b
; GEN2-NEXT:  [[L:%[0-9]+]] = add i32 %x.lo, %a
; GEN2-NEXT:  %u = add i32 [[L]], %b
; CHECK:      attributes #{{[0-9]+}} = { {{.*}}"tpc-kernel"="true" "tpc-params-num"="3" }
define void @kernel(i32 %a, i64 %x, i32 %b) #0 {
  %w = zext i32 %a to i64
  %s = add i64 %x, %w
  %t = trunc i64 %s to i32
  %u = add i32 %t, %b
  store i32 %u, ptr addrspace(1) @q, align 4
  ret void
}

attributes #0 = { "tpc-kernel"="true" }
