//===-- tpc-library-gaudi2.c - The TPC function library for gaudi2 -*- C -*-===//
//
// The code of the functions that the library headers declare (tpc-lane.h
// and the others that tpc-special.h includes), one source per header. The
// build compiles it with the
// clang it builds, with -tpc-library, into tpc-library-gaudi2.bc in the
// resource directory, and the driver links that into every gaudi2 kernel with
// -mlink-builtin-bitcode: only the functions a kernel calls are linked, and
// they are inlined. Parsing these bodies in every kernel instead cost about
// 30 ms a compile.
//
// It is compiled at -O0 without optnone and without the LLVM passes, so a
// kernel gets the same IR as from bodies in its own source and optimizes it
// at its own -O level. Every function is always_inline. The functions of
// tpc-special.h that these call stay inline definitions in the kernel: only
// a declaration in the kernel takes a definition from the library.
//
//===----------------------------------------------------------------------===//

#include "tpc-lane.c"
#include "tpc-reduce.c"
#include "tpc-descriptor.c"
#include "tpc-random.c"
#include "tpc-math-exp.c"
#include "tpc-math.c"
#include "tpc-int64.c"
#include "tpc-mx.c"
