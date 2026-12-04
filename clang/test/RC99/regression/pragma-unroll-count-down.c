// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck %s

// loop_unroll on a loop that counts down with a constant trip count
// (LOOP start > bound, compare >): the machine unroller computed its
// iterations count as 0 (the loop "never taken") and left it alone, where
// Habana's compiler unrolls it.

void main(tensor in, tensor out) {
  int5 c = 0;
  #pragma loop_unroll(4)
  for (int row = 128; row > 0; --row) {
    c[1] = row - 1;
    v_f32_st_tnsr(c, out, v_f32_ld_tnsr_b(c, in) * (float)row);
  }
  #pragma loop_unroll(4) unaligned_trip_count
  for (int row = 99; row > 69; --row) {
    c[1] = row;
    v_f32_st_tnsr(c, out, v_f32_ld_tnsr_b(c, in) - 1.0f);
  }
}

// CHECK: loop 128, 0, -4, >
// CHECK-COUNT-4: st_tnsr
// CHECK: loop 99, 71, -4, >
// CHECK-COUNT-4: st_tnsr
// CHECK: loop {{%S[0-9]+}}, 69, -1, >
