// RUN: not %tpc_clang -march=gaudi2 -O0 -S %s -o /dev/null 2>&1 | FileCheck %s
// RUN: not %tpc_clang -march=gaudi2 -O2 -S %s -o /dev/null 2>&1 | FileCheck %s
// RUN: not %tpc_clang -march=gaudi2 -O0 -DSTRUCT -S %s -o /dev/null 2>&1 | FileCheck --check-prefix=STRUCT %s
// RUN: not %tpc_clang -march=gaudi2 -O2 -DSTRUCT -S %s -o /dev/null 2>&1 | FileCheck --check-prefix=STRUCT %s

// A call to a function without a definition is reported by instruction
// selection. An argument passed in memory (a float128, int128, float256 or a
// struct passed by value) is an alloca that the Globalizer moves to a global
// first, and it stopped on an unreachable ("Unexpected function call") at the
// call. Habana's compiler crashes on these too (segfault); for a bfloat128
// argument both report the function.

// CHECK: Function 'f' is used but not defined
// STRUCT: Function 'g' is used but not defined

#ifdef STRUCT
struct S { int a[8]; };
int g(struct S s);

void main(tensor a, int n) {
  struct S s;
  for (int i = 0; i < 8; i++)
    s.a[i] = n + i;
  s_i32_st_l(0, g(s));
}
#else
bfloat128 f(float128 x);

void main(tensor a, tensor out) {
  int5 c = 0;
  float128 x;
  x.v1 = v_f32_ld_tnsr_b(c, a);
  x.v2 = x.v1;
  v_bf16_st_tnsr(c, out, f(x));
}
#endif
