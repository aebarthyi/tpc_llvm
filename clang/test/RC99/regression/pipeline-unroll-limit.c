// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=loop-unroll -Rpass=pipeliner -DTRIPS=40 %s -o /dev/null 2>&1 | FileCheck --check-prefix=WHOLE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=loop-unroll -DTRIPS=16 %s -o /dev/null 2>&1 | FileCheck --check-prefix=UNROLL %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=loop-unroll -DTRIPS=n %s -o /dev/null 2>&1 | FileCheck --check-prefix=UNROLL %s

// The loop of pipeline-iterative-search.c carries a sum, so it is unrolled in
// order to overlap its iterations. Four copies take 220 cycles, more than the
// MachinePipeliner accepts (128), while one is pipelined at 55. So a loop that
// is known to run at least 32 times is unrolled only as far as its copies have
// at most 128 vector operations, here not at all
// (TPCTTIImpl::getUnrollingPreferences). One that runs less often, or whose
// trip count is not known, may not make up for the prologue and epilogue of a
// pipelined loop: it is still unrolled by 4.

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

void main(tensor activation, tensor packed, tensor scales, tensor output, int n) {
  float64 acc = 0.0f;
  for (int k = 0; k < 512 * TRIPS; k += 512) {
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

// WHOLE-NOT: unrolled loop by a factor
// WHOLE: remark: Pipelined succesfully!
// WHOLE-NOT: unrolled loop by a factor

// UNROLL: remark: unrolled loop by a factor of 4
