// REQUIRES: asserts
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o /dev/null -mllvm -debug-only=tpcsched 2>&1 | FileCheck %s

// A CONVERT of all lanes reads a register pair, so a 32-bit product goes into
// both halves: the second half is a copy of the first, which is not coalesced
// and becomes a VPU MOV. The scheduler gave its edges latency 1, as for a copy
// that goes away, so the multiply, the copy and the CONVERT looked 6 cycles
// long where they take 10: 6 from the multiply to the MOV, 4 from the MOV.

void main(tensor a, tensor b, tensor out) {
  const int5 c = {0, 0, 0, 0, 0};
  float64_pair_t pair;
  pair.v1 = v_f32_ld_tnsr_b(c, a) * v_f32_ld_tnsr_b(c, b);
  pair.v2 = pair.v1;
  v_f32_st_tnsr(c, out, v_convert_bf16_to_f32_all_b(v_convert_f32_to_bf16_all_b(pair)).v1);
}

// CHECK:      --- Scheduled DAG ---
// CHECK:      SU({{[0-9]+}}): %[[R:[0-9]+]].sub_1:drf = COPY %[[R]].sub_0:drf
// CHECK-NEXT:   # preds left
// CHECK:        Predecessors:
// CHECK-NEXT:     SU({{[0-9]+}}): Data Latency=6 Reg=%[[R]]
// CHECK-NEXT:   Successors:
// CHECK-NEXT:     SU({{[0-9]+}}): Data Latency=4 Reg=%[[R]]
