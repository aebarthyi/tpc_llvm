// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK,MASKR
// RUN: %tpc_clang -march=gaudi -O2 -S %s -o - | FileCheck %s --check-prefixes=CHECK,MASKI
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s --check-prefixes=CHECK,MASKR
// RUN: %clang_cc1 -fsyntax-only -std=rc99 -triple tpc-none-none -long-irf -DIRF44 -verify=irf44 %s

// An int5 lane chosen at run time (GitHub issue #7), which Habana's compiler
// accepts in C. A read is a select over the five lanes (MOV_IRF_DIM and
// predicated MOVs); a write is SET_INDX with the dimension mask 1 << dim in a
// mask register (greco+), or five SET_INDX under dim == lane (gaudi). With
// irf44 an access must still name its dimension.

#ifdef IRF44
void main(int dim) {
  int5 c = get_index_space_offset();
  c[dim] = 1;  // irf44-error{{index of vector type must be a constant integer expression}}
}
#else
void main(tensor in, tensor out, int dim, int k) {
  int5 c = get_index_space_offset();
  c[dim] = c[k] + 1;
  v_f32_st_tnsr(c, out, v_f32_ld_tnsr_b(c, in));
}
#endif

// CHECK-DAG: mov_irf_dim  0x0 [[L0:%S[0-9]+]], [[C:%I[0-9]+]]
// CHECK-DAG: mov_irf_dim  0x4 [[L4:%S[0-9]+]], [[C]]
// CHECK-DAG: cmp_eq.i32  [[P4:%SP[0-9]+]], [[K:%S[0-9]+]], 0x4

// MASKR:     shl.i32  [[MASK:%S[0-9]+]], {{%S[0-9]+}}, {{%S[0-9]+}}
// MASKR:     mov  [[M:%M[0-9]+]], [[MASK]]
// MASKR:     set_indx  [[N:%I[0-9]+]], [[M]], [[V:%S[0-9]+]]
// MASKR-NOT: set_indx
// MASKR:     ld_tnsr  {{%V[0-9]+}}, 0x0, [[N]]

// MASKI:     set_indx  [[N:%I[0-9]+]], b00001, [[V:%S[0-9]+]], %SP{{[0-9]+}}
// MASKI:     set_indx  [[N]], b00010, [[V]], %SP{{[0-9]+}}
// MASKI:     set_indx  [[N]], b00100, [[V]], %SP{{[0-9]+}}
// MASKI:     set_indx  [[N]], b01000, [[V]], %SP{{[0-9]+}}
// MASKI:     set_indx  [[N]], b10000, [[V]], %SP{{[0-9]+}}
// MASKI:     ld_tnsr  {{%V[0-9]+}}, 0x0, [[N]]
