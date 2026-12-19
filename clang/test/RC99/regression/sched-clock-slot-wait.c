// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-asm-format=3 %s -o - | FileCheck %s

// Two sigmoids of independent vectors, each a long chain of VPU instructions.
// An instruction picked before its operands were ready that also had to wait
// for its slot moved the scheduler's clock on one cycle, not to the cycle it
// issues in. The clock fell behind; every other candidate looked further from
// ready than it was, and the scheduler ran one chain ahead of the other
// instead of side by side: the loop took 195 bundles, now 167. The loop is
// kept from the pipeliner, which takes it since loops up to 128 cycles are
// pipelined: this is about the list schedule.

void main(tensor x, tensor y, tensor out) {
  const int5 off = get_index_space_offset(), end = off + get_index_space_size();
#pragma clang loop pipeline(disable)
  for (int t = off[0]; t < end[0]; t++) {
    int5 c = {0, t, 0, 0, 0};
    float64 m[2];
#pragma unroll
    for (int h = 0; h < 2; h++) {
      c[0] = 64 * h;
      const float64 g = v_f32_ld_tnsr_b(c, x);
      m[h] = v_reciprocal_f32(1.0f + v_exp_f32(-v_f32_abs_b(g))) * v_f32_ld_tnsr_b(c, y);
    }
    c[0] = 0;
    float128 p;
    p.v1 = m[0];
    p.v2 = m[1];
    v_bf16_st_tnsr(c, out, v_convert_f32_to_bf16_all_b(p, SW_RHNE));
  }
}

// The table lookups of the two chains issue in consecutive bundles.
// CHECK:      get_lut_entry_and_interval_start.f32 D{{[0-9]+}}, V{{[0-9]+}}, 0x11
// CHECK-NEXT: get_lut_entry_and_interval_start.f32 D{{[0-9]+}}, V{{[0-9]+}}, 0x11
// CHECK:      get_lut_entry_and_interval_start.f32 D{{[0-9]+}}, V{{[0-9]+}}, 0x10
// CHECK-NEXT: get_lut_entry_and_interval_start.f32 D{{[0-9]+}}, V{{[0-9]+}}, 0x10
