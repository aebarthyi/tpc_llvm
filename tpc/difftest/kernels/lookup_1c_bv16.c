// A 16-bit LOOKUP_1C with switches 0 (v_bf16_/v_i16_/v_u16_lookup_1c) is BV16 in
// Habana's compiler, and its library relies on it (cast_packed_nf4_to_bf16 passes 0);
// the fork made it BV32.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  u16 128
// DIFFTEST: out bf16 128
// DIFFTEST: out i16 128

void main(tensor a, tensor out, tensor out_i) {
  int5 c = 0;
  const ushort128 x = v_u16_ld_tnsr_b(c, a);
  v_bf16_st_tnsr(c, out, v_bf16_lookup_1c(x, 456, 0, 0, 1, 0));
  v_i16_st_tnsr(c, out_i, v_i16_lookup_1c(x, 456, 0, 0, 1, 0));
}
