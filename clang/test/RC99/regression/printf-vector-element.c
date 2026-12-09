// RUN: %tpc_clang -march=gaudi2 -O0 -S -emit-llvm %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -c %s -o /dev/null

// printf of a vector element (GitHub issue #7). printf_2 expands the value
// in each arm of a _Generic; the arms that call printf_l and printf_ul were
// not exempted from the rule against vector element access, so every such
// printf was rejected ("access to elements of type 'float64' ... is not
// allowed") since printf_l and printf_ul were added.

#pragma tpc_printf(enable)

void main(tensor in) {
  int5 c = get_index_space_offset();
  float64 x = v_f32_ld_tnsr_b(c, in);
  printf("v %f\n", x[0]);
  int64 n = v_i32_ld_tnsr_b(c, in);
  printf("n %d\n", n[3]);
}

// The element is printed through a store of its vector.
// CHECK: call void @llvm.tpc.st.tnsr.v64f32(<5 x i32> {{%.*}}, i8 1, <64 x float> {{%[0-9]+}},
// CHECK: call void @llvm.tpc.st.tnsr.v64i32(<5 x i32> {{%.*}}, i8 1, <64 x i32> {{%[0-9]+}},
