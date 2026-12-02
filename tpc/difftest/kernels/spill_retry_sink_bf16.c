// A row keeps its 40 bf16 tiles in registers between the sum of squares and
// the scaling, and LICM hoists the 40 weight tiles, converted to f32, out of
// the row loop: about 120 vectors for 40 registers, and the rsqrt lookups
// leave 16 KB of VLM for the spills. The fork failed to build it ("Too many
// vector spills"); its third code generation now leaves the weights in the
// loop, next to their uses.
//
// Always -O2: at -O0 the locals alone take 111 KB of VLM. The fork reports
// that, and Habana's code stores past the end of the VLM (simulator: "Wrong
// VLM address").
//
// DIFFTEST: arch gaudi2
// DIFFTEST: cflags -O2
// DIFFTEST: in  bf16 5120 3 range=-2,2
// DIFFTEST: in  bf16 5120 range=-2,2
// DIFFTEST: out bf16 5120 3
// DIFFTEST: index-space 1 3

#define TILES(F) \
  F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) \
  F(10) F(11) F(12) F(13) F(14) F(15) F(16) F(17) F(18) F(19) \
  F(20) F(21) F(22) F(23) F(24) F(25) F(26) F(27) F(28) F(29) \
  F(30) F(31) F(32) F(33) F(34) F(35) F(36) F(37) F(38) F(39)

void main(tensor in, tensor weight, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = start + get_index_space_size();
  for (int row = start[1]; row < end[1]; ++row) {
    float128 squares = {0};
#define LOAD(T) \
    const bfloat128 x##T = v_bf16_ld_tnsr_b((int5){T * 128, row}, in); \
    squares = v_bf16_mac_acc32_b(x##T, x##T, squares, (e_no_negation) << 1);
    TILES(LOAD)
#undef LOAD
    const float64 scale = v_rsqrt_f32(squares.v1 + squares.v2 + 1.0f);
#define SCALE(T) { \
      const float128 w = v_convert_bf16_to_f32_all_b( \
          v_bf16_ld_tnsr_b((int5){T * 128, 0}, weight)); \
      float128 v = v_convert_bf16_to_f32_all_b(x##T); \
      v.v1 = v.v1 * scale * w.v1; \
      v.v2 = v.v2 * scale * w.v2; \
      v_bf16_st_tnsr((int5){T * 128, row}, out, v_convert_f32_to_bf16_all_b(v)); \
    }
    TILES(SCALE)
#undef SCALE
  }
}
