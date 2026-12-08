// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DBRANCH %s -o - | FileCheck %s

// A row that is copied and also widened in linear order. The load unpacks, so
// that the conversion gives the linear order by itself, and the store of the
// row as it is packs. The store kept its switches, which is wrong after an
// unpacking load, so the loads were left alone and shuffles put the converted
// elements in order. With BRANCH the row comes from one of two tensors or is
// zero (deepseek_v41_mla_gather).

// CHECK-NOT: mov_dg
// CHECK:     ld_tnsr unpack
// CHECK-NOT: mov_dg
// CHECK-DAG: convert.bf16 all_lanes target_type=fp32
// CHECK-DAG: st_tnsr pack
// CHECK-NOT: mov_dg
// CHECK:     halt

void main(tensor a, tensor b, tensor copy, tensor wide, int n, int rows) {
  for (int y = 0; y < n; y++) {
    int5 c = {0, y, 0, 0, 0};
#ifdef BRANCH
    bfloat128 v = 0;
    if (y < rows)
      v = v_bf16_ld_tnsr_b(c, a);
    else if (y > 2 * rows)
      v = v_bf16_ld_tnsr_b(c, b);
#else
    bfloat128 v = v_bf16_ld_tnsr_b(c, a);
#endif
    v_bf16_st_tnsr(c, copy, v);
    float128 w = convert_bfloat128_to_float128(v, SW_LINEAR);
    v_f32_st_tnsr(c, wide, w.v1);
    c[0] = 64;
    v_f32_st_tnsr(c, wide, w.v2);
  }
}
