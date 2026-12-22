; RUN: not opt -mtriple=tpc -mcpu=gaudi2 -passes=tpc-expand-arbitrary-fp -disable-output %s 2>&1 | FileCheck %s
; RUN: not opt -mtriple=tpc -mcpu=gaudi -passes=tpc-expand-arbitrary-fp -disable-output %s 2>&1 | FileCheck --check-prefix=GAUDI %s

; What the backend cannot convert is an error with a reason.

; CHECK: conversion from Float8E5M2: the format is not supported
define float @format(i8 %c) {
  %r = call float @llvm.convert.from.arbitrary.fp.f32.i8(i8 %c, metadata !"Float8E5M2")
  ret float %r
}

; CHECK: conversion to Float8E8M0FNU: conversions to a scale are not supported
define i8 @to_scale(float %x) {
  %r = call i8 @llvm.convert.to.arbitrary.fp.i8.f32(float %x, metadata !"Float8E8M0FNU", metadata !"round.tonearest", i1 true)
  ret i8 %r
}

; CHECK: conversion to Float8E4M3FN: only rounding to nearest is supported
define i8 @rounding(float %x) {
  %r = call i8 @llvm.convert.to.arbitrary.fp.i8.f32(float %x, metadata !"Float8E4M3FN", metadata !"round.towardzero", i1 true)
  ret i8 %r
}

; CHECK: conversion to Float8E4M3FN: only saturating conversions are supported
define i8 @no_saturation(float %x) {
  %r = call i8 @llvm.convert.to.arbitrary.fp.i8.f32(float %x, metadata !"Float8E4M3FN", metadata !"round.tonearest", i1 false)
  ret i8 %r
}

; CHECK: conversion from Float8E4M3FN: only f32 and bf16 are supported
define half @type(i8 %c) {
  %r = call half @llvm.convert.from.arbitrary.fp.f16.i8(i8 %c, metadata !"Float8E4M3FN")
  ret half %r
}

; GAUDI: conversion from Float8E4M3FN: the processor has no 8-bit floats
define <256 x bfloat> @vector(<256 x i8> %c) {
  %r = call <256 x bfloat> @llvm.convert.from.arbitrary.fp.v256bf16.v256i8(<256 x i8> %c, metadata !"Float8E4M3FN")
  ret <256 x bfloat> %r
}
