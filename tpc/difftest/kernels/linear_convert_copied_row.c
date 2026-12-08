// Rows that are copied as they are and also widened in linear order, 16 to 32
// bits and 8 to 16 bits, directly and from one of two tensors or zero: the
// loads may unpack when the stores of the copies pack.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  bf16 256 8
// DIFFTEST: in  bf16 256 8
// DIFFTEST: in  f8_143 256 8
// DIFFTEST: out bf16 256 8
// DIFFTEST: out f32  256 8
// DIFFTEST: out bf16 256 8
// DIFFTEST: out f32  256 8
// DIFFTEST: out f8_143 256 8
// DIFFTEST: out bf16 256 8
// DIFFTEST: index-space 2 8
// DIFFTEST: scalar i32 3

void main(tensor a, tensor b, tensor q, tensor copy, tensor wide, tensor copy2,
          tensor wide2, tensor copyq, tensor wideq, int rows) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int y = start[1]; y < end[1]; y++) {
    for (int x = start[0] * 128; x < end[0] * 128; x += 128) {
      int5 c = {x, y, 0, 0, 0}, h = {x + 64, y, 0, 0, 0};
      bfloat128 v = v_bf16_ld_tnsr_b(c, a);
      v_bf16_st_tnsr(c, copy, v);
      float128 w = convert_bfloat128_to_float128(v, SW_LINEAR);
      v_f32_st_tnsr(c, wide, w.v1);
      v_f32_st_tnsr(h, wide, w.v2);

      bfloat128 u = 0;
      if (y < rows)
        u = v_bf16_ld_tnsr_b(c, a);
      else if (y > rows + 1)
        u = v_bf16_ld_tnsr_b(c, b);
      v_bf16_st_tnsr(c, copy2, u);
      w = convert_bfloat128_to_float128(u, SW_LINEAR);
      v_f32_st_tnsr(c, wide2, w.v1);
      v_f32_st_tnsr(h, wide2, w.v2);
    }
    int5 c = {0, y, 0, 0, 0};
    if (start[0] == 0) {
      minifloat256 m = v_f8_ld_tnsr_b(c, q);
      v_f8_st_tnsr(c, copyq, m);
      bfloat256 wb = convert_minifloat256_to_bfloat256(m, SW_LINEAR);
      v_bf16_st_tnsr(c, wideq, wb.v1);
      c[0] = 128;
      v_bf16_st_tnsr(c, wideq, wb.v2);
    }
  }
}
