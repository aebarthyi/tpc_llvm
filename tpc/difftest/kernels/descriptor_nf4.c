// cast_packed_nf4_to_f32 and cast_packed_nf4_to_bf16: table lookups of
// random 32- and 16-bit inputs (every bit pattern of the low bits, and
// random high bits), plus a row of each of 0, all ones and the lane id.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 16
// DIFFTEST: in  u16 128 16
// DIFFTEST: out f32 64 19
// DIFFTEST: out bf16 128 19

void main(tensor in32, tensor in16, tensor out32, tensor out16) {
  int5 c = 0;
  for (int y = 0; y < 16; y++) {
    c[1] = y;
    v_f32_st_tnsr(c, out32, cast_packed_nf4_to_f32(v_u32_ld_tnsr_b(c, in32)));
    v_bf16_st_tnsr(c, out16, cast_packed_nf4_to_bf16(v_u16_ld_tnsr_b(c, in16)));
  }
  c[1] = 16;
  v_f32_st_tnsr(c, out32, cast_packed_nf4_to_f32(0));
  v_bf16_st_tnsr(c, out16, cast_packed_nf4_to_bf16(0));
  c[1] = 17;
  v_f32_st_tnsr(c, out32, cast_packed_nf4_to_f32(0xffffffffU));
  v_bf16_st_tnsr(c, out16, cast_packed_nf4_to_bf16(0xffff));
  c[1] = 18;
  v_f32_st_tnsr(c, out32, cast_packed_nf4_to_f32(read_lane_id_4b_b()));
  v_bf16_st_tnsr(c, out16, cast_packed_nf4_to_bf16(read_lane_id_2b_b()));
}
