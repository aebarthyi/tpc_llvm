// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --implicit-check-not='lut_ptr {{.*}}, 0x'
// RUN: %tpc_clang -march=greco -O2 -S %s -o - | FileCheck %s --implicit-check-not='lut_ptr {{.*}}, 0x'
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o - | FileCheck %s --implicit-check-not='lut_ptr {{.*}}, 0x'

// With the lut_ptr switch a lookup reads its function id from an SRF; the
// field the immediate form encodes is a register number then. The fork
// selected the immediate form for a constant id, so `lookup_1c ... lut_ptr
// ..., 0x3` read the LUT pointer through whatever S3 held (the simulator
// crashed on the 1Cat DeepSeek V4 top-k router). The constant now goes to a
// register first, as in Habana's compiler. Lookups without lut_ptr keep the
// immediate.

void main(tensor in, tensor out) {
  const float64 x = v_f32_ld_tnsr_b((int5){0}, in);
  const uint64 i = (uint64)v_convert_f32_to_i32_b(x, SW_RD);
  const float64 c0 = v_f32_lookup_1c(i, 3, SW_LUT_PTR, (float64){0});
  const float64_pair_t c12 = v_f32_lookup_2c(i, 3, SW_LUT_PTR, (float64_pair_t){0});
  const float64 d0 = v_f32_lookup_1c(i, 0x81, 0, (float64){0});
  v_f32_st_tnsr((int5){0, 0}, out, c0 + c12.v1 + c12.v2 + d0);
}

// CHECK-DAG: lookup_1c BV32 lut_ptr {{(part[12] )?}}%V{{[0-9]+}}, %V{{[0-9]+}}, %S{{[0-9]+}}
// CHECK-DAG: lookup_2c BV32 lut_ptr {{(part[12] )?}}%D{{[0-9]+}}, %V{{[0-9]+}}, %S{{[0-9]+}}
// CHECK-DAG: lookup_1c BV32 {{(part[12] )?}}%V{{[0-9]+}}, %V{{[0-9]+}}, 0x81
