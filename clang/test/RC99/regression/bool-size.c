// RUN: %tpc_clang -march=gaudi2 -O1 -S -emit-llvm %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O1 -S -emit-llvm -x c++ %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi -O1 -S -emit-llvm %s -o - | FileCheck %s

// bool is 4 bytes, as in Habana's compiler. It was 1 byte, while a store to
// scalar local memory writes 4: each element of an array of bools overwrote the
// next three.

#ifdef __cplusplus
#define _Static_assert static_assert
#define _Alignof alignof
#endif

struct Mark {
  bool odd;
  int value;
  bool big;
};
struct Flags {
  bool a : 1;
  bool b : 1;
};
_Static_assert(sizeof(bool) == 4 && _Alignof(bool) == 4, "");
_Static_assert(sizeof(bool[8]) == 32, "");
_Static_assert(sizeof(struct Mark) == 12 && sizeof(struct Flags) == 4, "");
// The others are as they were, and as Habana's.
_Static_assert(sizeof(char) == 1 && sizeof(short) == 2, "");
_Static_assert(sizeof(bool256) == 32 && sizeof(bool64) == 8, "");

// CHECK: @x = {{.*}}addrspace(1) global [8 x i32]
// CHECK-DAG: store i32 %{{.*}}, ptr addrspace(1)
// CHECK-DAG: load i32, ptr addrspace(1)

void main(tensor in, tensor out, int k) {
  bool x[8];
  int5 c = {0, 0, 0, 0, 0};
  for (int j = 0; j < 8; j++) {
    c[0] = j;
    x[j] = s_i32_ld_g(gen_addr(c, in)) > 3;
  }
  s_i32_st_g(gen_addr(c, out), x[k]);
}
