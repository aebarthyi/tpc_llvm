// The fork's MX types and functions (tpc-mx.h) for a compiler that lacks them,
// such as Habana's tpc-clang: bytes for the types, and the library's own source
// as static functions, so both compilers build the same code. The fork's
// compiler skips this.
#ifndef TPC_MX_H_INCLUDED
typedef uchar256 e4m3fn256, e8m0fnu256, e2m1fn256, e2m1fn512;
#define as_e4m3fn256(x) as_uchar256(x)
#define as_e8m0fnu256(x) as_uchar256(x)
#define as_e2m1fn256(x) as_uchar256(x)
#define as_e2m1fn512(x) as_uchar256(x)
#define __TPC_MX_FN static inline __attribute__((always_inline))
#include "../../../../clang/lib/Headers/tpclib/library/tpc-mx.c"
#endif
