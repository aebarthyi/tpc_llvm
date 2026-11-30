// convert_bfloat256_to_minihalf256 with SW_CLIP_FP, and with SW_LINEAR | SW_CLIP_FP:
// Habana's compiler emits CONVERT ... clip_fp. The fork's front end asserted in
// emit_CONVERT_TO, which allowed only rounding modes and SW_LINEAR.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  bf16 128 2 range=-70000,70000
// DIFFTEST: out f8_152 256 2

void main(tensor in, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  bfloat256 x;
  x.v1 = v_bf16_ld_tnsr_b(c, in);
  c[1] = 1;
  x.v2 = v_bf16_ld_tnsr_b(c, in);
  c[1] = 0;
  v_h8_st_tnsr(c, out,
               convert_bfloat256_to_minihalf256(x, SW_RHNE | SW_CLIP_FP));
  c[1] = 1;
  v_h8_st_tnsr(c, out,
               convert_bfloat256_to_minihalf256(
                   x, SW_RHNE | SW_CLIP_FP | SW_LINEAR));
}
