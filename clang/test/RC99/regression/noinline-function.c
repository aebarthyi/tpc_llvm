// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// A function that is neither static nor inlined (GitHub issue #7) stopped
// the backend with "Function 'add1' is used but not defined": RC99 makes
// every function inline, C gives an inline function with external linkage no
// body, and noinline kept it from being inlined. TPC has no calls, so the
// attribute is dropped and the function is inlined, as in Habana's compiler.

__attribute__((noinline)) int add1(int v) { return v + 3; }

void main(tensor out, int k) {
  int5 c = get_index_space_offset();
  c[0] = add1(k);
  v_f32_st_tnsr(c, out, (float64)1.0f);
}

// CHECK: add.i32  %S{{[0-9]+}}, %S{{[0-9]+}}, 0x3
// CHECK: st_tnsr
