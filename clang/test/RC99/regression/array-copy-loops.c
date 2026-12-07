// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DWINDOW %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DWINDOW -DSCALAR %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DWINDOW -DLEN=m %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DLEN=m %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DLEN=m -DSCALAR %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DWINDOW %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DWINDOW -DSCALAR %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DWINDOW -DLEN=m %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DLEN=m %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O2 -c -DLEN=m -DSCALAR %s -o /dev/null

// Loops that LoopIdiomRecognize must leave alone on TPC. A window moved by one
// place, x[j] = x[j + 1], became a memmove, which the Globalizer did not know:
// an assertion, or wrong values from a release build (GitHub issue #6,
// ink_convp.c). A copy of a run-time length became a memcpy that could not be
// lowered ("cannot lower memory intrinsic in address space 2").

// CHECK:     define {{.*}}void @main
// CHECK-NOT: @llvm.mem{{cpy|move}}

#ifndef LEN
#define LEN 7
#endif
#ifdef SCALAR
typedef int elem;
#define LD(c, t) s_i32_ld_g(gen_addr(c, t))
#define ST(c, t, v) s_i32_st_g(gen_addr(c, t), v)
#else
typedef int64 elem;
#define LD(c, t) v_i32_ld_tnsr_b(c, t)
#define ST(c, t, v) v_i32_st_tnsr(c, t, v)
#endif

void main(tensor in, tensor out, int n, int k, int m) {
  elem x[16], y[16];
  for (int j = 0; j < 16; j++) {
    int5 c = {0, j, 0, 0, 0};
    x[j] = LD(c, in);
    y[j] = x[j] * 3;
  }
  for (int t = 0; t < n; t++) {
    int5 c = {0, t, 0, 0, 0};
    ST(c, out, x[k]);
#ifdef WINDOW
    for (int j = 0; j < LEN; j++) x[j] = x[j + 1];
#else
    for (int j = 0; j < LEN; j++) x[j] = y[j];
#endif
    c[1] = t + 16;
    x[LEN] = y[t & 15] = LD(c, in);
  }
}
