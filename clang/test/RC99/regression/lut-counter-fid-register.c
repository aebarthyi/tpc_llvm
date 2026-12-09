// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s

// A LOOKUP whose function id the compiler keeps in a register (here with
// SW_LUT_PTR, in a loop) crashed the LUT cache counter, which read the id as
// an immediate (GitHub issue #7). Habana's compiler builds the same form.

void main(tensor in, tensor out, int rows, int n) {
  for (int r = 0; r < rows; r++)
    for (int j = 0; j < n; j += 128) {
      int5 c = {j, r, 0, 0, 0};
      ushort128 idx = v_u16_ld_tnsr_b(c, in);
      ushort256 pr = v_u16_lookup_2c(idx, 0, SW_LUT_PTR | SW_BV16, (ushort256){0});
      v_u16_st_tnsr(c, out, v_u16_sel_eq_u16_b(idx & (ushort128)256, 0, pr.v1, pr.v2));
    }
}

// CHECK: lookup_2c   BV16 lut_ptr %D{{[0-9]+}}, %V{{[0-9]+}}, %S{{[0-9]+}}
