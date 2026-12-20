// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -DNARROW -S %s -o - | FileCheck %s --check-prefix=NARROW

// Where the predicate is false, the result is the income. Every instruction of
// the conversion was predicated instead, the ones before the last without the
// income, and the result was whatever their registers held. Now only the last
// one is, or a move of the income over the result.

void main(tensor in, tensor key, tensor out, int p) {
  int5 c = {0};
#ifdef NARROW
  float128 x;
  x.v1 = v_f32_ld_tnsr_b(c, in);
  x.v2 = v_f32_ld_tnsr_b(c, key) + x.v1;
  v_bf16_st_tnsr(c, out, v_convert_f32_to_bf16_all_b(x, SW_LINEAR, (bfloat128)3.0bf, p == 1, 0));
#else
  char256 x = v_i8_ld_tnsr_b(c, in) ^ v_i8_ld_tnsr_b(c, key);
  short256 w;
  w.v1 = 11;
  w.v2 = 12;
  w = v_convert_i8_to_i16_all_b(x, SW_LINEAR, w, p == 1, 0);
  v_i16_st_tnsr(c, out, w.v1);
  c[1] = 1;
  v_i16_st_tnsr(c, out, w.v2);
#endif
}

// CHECK-LABEL: main:
// CHECK-NOT:   {{(unpack|mov_dg|mov_g) .*%SP}}
// CHECK:       convert.i8 all_lanes target_type=int16 rhne %D0, %V{{[0-9]+}}, %SP1
// CHECK-NOT:   {{(convert|unpack|mov_dg|mov_g) }}
// CHECK:       halt

// NARROW-LABEL: main:
// NARROW-NOT:   {{(convert.f32|pack.bf16|mov_dg) .*%SP}}
// NARROW:       mov.bf16 %V{{[0-9]+}}, 0x4040, !%SP1
// NARROW-NOT:   {{(convert.f32|pack.bf16|mov_dg) }}
// NARROW:       halt
