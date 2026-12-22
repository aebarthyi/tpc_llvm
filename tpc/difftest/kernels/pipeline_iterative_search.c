// Rows of MXFP4 weights times vectors, as tpc/bench's gemv_mxfp4_f32: a loop
// that fills the vector slot, for which only the MachinePipeliner's iterative
// search finds a schedule (MachinePipeliner.cpp, IterativeScheduler). The loop
// is known to run 40 times; uncarried_coordinate_rows.c has one that this
// search schedules with a run-time count and iterations left after the kernel.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 20480 2
// DIFFTEST: in  u8 10240 2
// DIFFTEST: in  u8 640 2
// DIFFTEST: out f32 64 2
// DIFFTEST: index-space 1

#include "../../bench/kernels/mx/compat.h"

// Small integers, so that no sum depends on how a NaN is written.
static inline float64 load(int5 c, tensor activation) {
  const uint64 bytes = v_u32_ld_tnsr_b(c, activation, SW_UNPACK | SW_UNPCK_8_TO_32);
  return convert_uint64_to_float64(bytes, 0);
}

static inline float64 dot256(tensor activation, int5 ac, e2m1fn256 codes,
                             float256 s, float64 acc) {
  const float256 w = convert_e2m1fn_to_f32(codes);
  acc = v_f32_mac_b(w.v1 * s.v1, load(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v2 * s.v2, load(ac, activation), acc);
  ac[0] += 64;
  acc = v_f32_mac_b(w.v3 * s.v3, load(ac, activation), acc);
  ac[0] += 64;
  return v_f32_mac_b(w.v4 * s.v4, load(ac, activation), acc);
}

static inline float64 row(tensor activation, tensor packed, tensor scales,
                          int r) {
  float64 acc = 0.0f;
  for (int k = 0; k < 20480; k += 512) {
    const int5 pc = {k / 2, r};
    const int5 sc = {k / 32, r};
    const int5 ac = {k, r};
    const int5 ac2 = {k + 256, r};
    const uchar256 codes = v_u8_ld_tnsr_b(pc, packed, SW_UNPACK | SW_UNPCK_4_TO_8);
    // Scales of 2^-7 to 2^8.
    const e8m0fnu256 s = as_e8m0fnu256((v_u8_ld_tnsr_b(sc, scales) & 15) + 120);
    acc = dot256(activation, ac, as_e2m1fn256(codes), mx_expand_scales32_f32(s, 0), acc);
    acc = dot256(activation, ac2, as_e2m1fn256(codes >> 4), mx_expand_scales32_f32(s, 8), acc);
  }
  return acc;
}

void main(tensor activation, tensor packed, tensor scales, tensor out) {
  for (int r = 0; r < 2; r++)
    v_f32_st_tnsr((int5){0, r}, out, row(activation, packed, scales, r));
}
