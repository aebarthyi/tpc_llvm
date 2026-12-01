// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: %tpc_clang -march=gaudi -fsyntax-only %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DKERNEL %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi -O2 -S -DKERNEL %s -o - | FileCheck %s --check-prefix=GAUDI
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DKERNEL %s -o %t.o
// RUN: llvm-objdump --triple=tpc -s -j .tpc_metadata %t.o | FileCheck %s --check-prefix=META
// RUN: %tpc_clang -march=gaudi2 -dM -E -x c /dev/null | FileCheck %s --check-prefix=MACROS

// long is 8 bytes and 4-byte aligned, as in Habana's compiler: the same
// sizes, offsets and predefined macros. size_t, ptrdiff_t and intptr_t stay
// 4 bytes, int64_t and intmax_t stay long long, and squeeze_cntr is an int.

#ifndef KERNEL
struct A { char c; long l; int i; };
struct B { long l; char c; };
union U { long l; int i[3]; };

_Static_assert(sizeof(long) == 8 && _Alignof(long) == 4, "");
_Static_assert(sizeof(unsigned long) == 8 && sizeof(1L) == 8, "");
_Static_assert(sizeof(struct A) == 16 && _Alignof(struct A) == 4, "");
_Static_assert(__builtin_offsetof(struct A, l) == 4, "");
_Static_assert(__builtin_offsetof(struct A, i) == 12, "");
_Static_assert(sizeof(struct B) == 12 && sizeof(union U) == 12, "");
_Static_assert(sizeof(long[5]) == 40, "");
_Static_assert(sizeof(2147483648) == 8, "");
_Static_assert(__SIZEOF_LONG__ == 8 && __LONG_WIDTH__ == 64, "");
_Static_assert(__LONG_MAX__ == 9223372036854775807L, "");
_Static_assert(__SIZEOF_SIZE_T__ == 4 && __SIZEOF_PTRDIFF_T__ == 4, "");
_Static_assert(__INTPTR_WIDTH__ == 32 && __SIG_ATOMIC_WIDTH__ == 64, "");
_Static_assert(_Generic((__INT_LEAST64_TYPE__)0, long : 1, default : 0), "");
_Static_assert(_Generic((__INT_FAST64_TYPE__)0, long : 1, default : 0), "");
#ifdef __gaudi2__
_Static_assert(_Generic((squeeze_cntr)0, int : 1, default : 0), "");
#endif
#ifdef __ILP32__
#error "long is 8 bytes"
#endif

void main() {}
#else

// A long argument takes two SRFs, low half first: y in S0, x in S1 and S2,
// z in S3. The parameter count in .tpc_metadata is 3, as in Habana's
// compiler.
void main(tensor out, int y, long x, int z) {
  int5 c = {0, 0, 0, 0, 0};
  long s = x + (long)y * z;
  long d = ((long)z << 7) - x;
  v_i32_st_tnsr(c, out, (int)(x >> 40));
  c[1] = 1;
  v_i32_st_tnsr(c, out, (int)(s >> 32));
  c[1] = 2;
  v_i32_st_tnsr(c, out, (int)(d >> 32));
}
#endif

// CHECK-DAG: ash.i32  %S{{[0-9]+}}, %S2, -0x8
// CHECK-DAG: mul.i32 upper32 %S{{[0-9]+}}, %S3, %S0
// CHECK-DAG: add.u32  %S{{[0-9]+}}, %S{{[0-9]+}}, %S1
// CHECK-DAG: add.i32 carry %S{{[0-9]+}}, %S{{[0-9]+}}, %S2
// CHECK-DAG: sub.u32  %S{{[0-9]+}}, %S{{[0-9]+}}, %S1
// CHECK-DAG: sub.i32 borrow %S{{[0-9]+}}, %S{{[0-9]+}}, %S2

// On gaudi, without the switches, compares give the carry and the borrow.
// GAUDI-NOT: carry
// GAUDI-NOT: borrow
// GAUDI: cmp_less.u32

// META: 0000 {{[0-9a-f]+}} {{[0-9a-f]+}} {{[0-9a-f]+}} 03

// MACROS-DAG: #define __INT64_TYPE__ long long int
// MACROS-DAG: #define __INTMAX_TYPE__ long long int
// MACROS-DAG: #define __INT_LEAST64_TYPE__ long int
// MACROS-DAG: #define __LONG_MAX__ 9223372036854775807L
// MACROS-DAG: #define __SIZEOF_LONG__ 8
// MACROS-DAG: #define __SIZE_TYPE__ unsigned int
// MACROS-NOT: ILP32
