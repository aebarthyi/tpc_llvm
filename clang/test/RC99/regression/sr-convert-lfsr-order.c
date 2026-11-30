// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// A CONVERT with stochastic rounding and a READ of LFSR both advance the VPU
// LFSR, so they stay in source order, as in Habana's compiler. The machine
// scheduler moved the READ (which depends on nothing) above the CONVERT (which
// waits for the loads): the CONVERT now has READ's implicit LFSR operands
// (TPCCarryDeps).

void main(tensor in, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  bfloat256 x;
  x.v1 = v_bf16_ld_tnsr_b(c, in);
  c[1] = 1;
  x.v2 = v_bf16_ld_tnsr_b(c, in);
  const minihalf256 s = v_convert_bf16_to_h8_all_b(x, SW_SR);
  const char256 r = read_lfsr_b();
  c[1] = 0;
  v_h8_st_tnsr(c, out, s);
  c[1] = 1;
  v_i8_st_tnsr(c, out, r);
}

// CHECK:     convert.bf16 all_lanes target_type=f8_152 sr
// CHECK:     READ {{.*}}LFSR
