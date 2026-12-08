// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// The inner loop is pipelined and starts at 0. The check that it runs often
// enough added to the start and compared the sum with the end inside the outer
// loop, because the start is a constant that is moved to a register there. Now
// the end is compared with the constant, before the outer loop.

// CHECK:      loop 0, %S0, 1, <
// CHECK-NOT:  {{^\.LBB0_}}
// CHECK:      cmp_grt.i32 [[P:%SP[0-9]+]], %S1, 0x4
// CHECK-NOT:  cmp_
// CHECK:      jmpr {{.*}}, ![[P]]
// CHECK:      loop {{.*}}, 2, <
// CHECK:      loop {{.*}}, %S1, 1, <
// CHECK-NOT:  {{cmp_|jmpr}}
// CHECK:      halt

void main(tensor in, tensor out, int rows, int n) {
  int list[64];
#pragma loop_unroll(1)
  for (int j = 0; j < 64; j++) list[j] = (j * 7) & 63;
  for (int t = 0; t < rows; t++) {
    int5 c = {0, 0, t, 0, 0}, o = {0, 0, t, 0, 0};
    for (int j = 0; j < n; j++) {
      c[1] = j;
      o[1] = list[j];
      v_f32_st_tnsr(o, out, v_f32_ld_tnsr_b(c, in));
    }
  }
}
