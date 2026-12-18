// The fork's MX functions (tpc-mx.h) for a compiler that lacks them, such as
// Habana's tpc-clang: the library's own source, as static functions, so both
// compilers build the same code. The fork's compiler skips this.
#ifndef TPC_MX_H_INCLUDED
#define __TPC_MX_FN static inline __attribute__((always_inline))
#include "../../../../clang/lib/Headers/tpclib/library/tpc-mx.c"
#endif
