// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --implicit-check-not=ash.i32

// Index space coordinates and sizes are never negative: dividing one by a
// power of two and taking the remainder need no correction for the sign
// (w2_ready_scale's n / 256 and n % 256 took five instructions each).

void main(tensor in, tensor out) {
  const int n = get_index_space_offset()[0] + get_index_space_size()[0];
  const int5 c = {n % 256, n / 256, 0, 0, 0};
  v_f32_st_tnsr(c, out, v_f32_ld_tnsr_b(c, in));
}

// CHECK-DAG: and.i32 {{%S[0-9]+}}, [[N:%S[0-9]+]], 0xff
// CHECK-DAG: shr.i32 {{%S[0-9]+}}, [[N]], 0x8
