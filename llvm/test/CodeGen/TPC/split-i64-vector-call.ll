; A function that is not inlined cannot take or return a vector of 32 longs.

; RUN: not llc -march=tpc -mcpu=gaudi2 -O0 %s -o /dev/null 2>&1 | FileCheck %s

; CHECK: function 'twice' is not inlined and has a 64-bit integer vector argument or result, which is not supported on this target

target triple = "tpc"

define <32 x i64> @twice(<32 x i64> %a) noinline {
  %w = bitcast <32 x i64> %a to <64 x i32>
  %s = add <64 x i32> %w, %w
  %r = bitcast <64 x i32> %s to <32 x i64>
  ret <32 x i64> %r
}

define void @main(ptr addrspace(2) %p) #0 {
  %a = load <32 x i64>, ptr addrspace(2) %p, align 256
  %t = call <32 x i64> @twice(<32 x i64> %a)
  store <32 x i64> %t, ptr addrspace(2) %p, align 256
  ret void
}

attributes #0 = { "tpc-kernel"="true" }
