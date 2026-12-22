// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-chain-unroll-count=1 -Rpass=pipeliner -Rpass-analysis=pipeliner %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-chain-unroll-count=1 -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -pipeliner-iterative-budget=0 %s -o /dev/null 2>&1 | FileCheck --check-prefix=NONE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-chain-unroll-count=1 -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -tpc-msched-iterative-live-vectors=8 %s -o /dev/null 2>&1 | FileCheck --check-prefix=NONE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-chain-unroll-count=1 -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -tpc-msched-iterative-gain=40 %s -o /dev/null 2>&1 | FileCheck --check-prefix=NONE %s

// A row of MXFP4 weights times a vector. The two halves of the weights share
// the load of their scales, and the vector slot is full at the lower bound of
// the initiation interval, 50. The swing order of the MachinePipeliner places
// each instruction once: the load as late as one half allows, which leaves no
// cycle for the other half's first multiplication at any interval. The
// iterative search (MachinePipeliner.cpp, IterativeScheduler) removes what is
// in the way and finds a schedule at the bound.
//
// Such a schedule is used only if its values fit the vector registers and it
// saves enough over the loop as it is (TPCModuloScheduling.cpp).

static inline float64 dot256(tensor activation, int5 ac, e2m1fn256 codes,
                             float256 s, float64 acc) {
  const float256 w = convert_e2m1fn_to_f32(codes);
  acc = v_f32_mac_b(w.v1 * s.v1, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v2 * s.v2, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v3 * s.v3, v_f32_ld_tnsr_b(ac, activation), acc);
  ac[0] += 64;
  return v_f32_mac_b(w.v4 * s.v4, v_f32_ld_tnsr_b(ac, activation), acc);
}

void main(tensor activation, tensor packed, tensor scales, tensor output) {
  float64 acc = 0.0f;
  for (int k = 0; k < 20480; k += 512) {
    const int5 pc = {k / 2};
    const int5 sc = {k / 32};
    const int5 ac = {k};
    const int5 ac2 = {k + 256};
    const uchar256 codes = v_u8_ld_tnsr_b(pc, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
    const e8m0fnu256 s = as_e8m0fnu256(v_u8_ld_tnsr_b(sc, scales));
    acc = dot256(activation, ac, as_e2m1fn256(codes), mx_expand_scales32_f32(s, 0), acc);
    acc = dot256(activation, ac2, as_e2m1fn256(codes >> 4), mx_expand_scales32_f32(s, 8), acc);
  }
  v_f32_st_tnsr((int5){0}, output, acc);
}

// CHECK: remark: Schedule found with Initiation Interval: 50,
// CHECK: remark: Pipelined succesfully!

// NONE: remark: Unable to find schedule
// NONE-NOT: Pipelined
