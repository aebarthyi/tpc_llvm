// transpose_tensor_2_dims and set_tensor_last_dim.
//  - out0: tensor 0 (64x3x5x2) read as 64x5x3x2 after dims 1 and 2 are
//    swapped; the coordinates depend on the new size of dim 1 (they are 0
//    there) so that the loads come after the swap (both compilers treat a
//    tensor load as reading no memory).
//  - out1: nine swaps on the descriptor of tensor 1 (not accessed), each
//    given as a scalar d0 | d1 << 4 | last << 8, where last is first written
//    with set_tensor_last_dim; after each, the five sizes, five strides, the
//    last dim and the configuration. The cases have the last dim equal to
//    d1, to d0, to neither, and d0 == d1.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 3 5 2
// DIFFTEST: in  i32 64 2 3 4 5
// DIFFTEST: out f32 64 5 3 2
// DIFFTEST: out i32 64 108
// DIFFTEST: scalar i32 0x410
// DIFFTEST: scalar i32 0x121
// DIFFTEST: scalar i32 0x442
// DIFFTEST: scalar i32 0x242
// DIFFTEST: scalar i32 0x333
// DIFFTEST: scalar i32 0x004
// DIFFTEST: scalar i32 0x341
// DIFFTEST: scalar i32 0x414
// DIFFTEST: scalar i32 0x440

#define PUT(v) (o[1] = row++, v_i32_st_tnsr(o, 3, (int)(v)))

void main(tensor in0, tensor in1, tensor out0, tensor out1,
          unsigned s0, unsigned s1, unsigned s2, unsigned s3, unsigned s4,
          unsigned s5, unsigned s6, unsigned s7, unsigned s8) {
  int5 o = 0;
  int row = 0;

  transpose_tensor_2_dims(0, 1, 2);
  const int zero = (int)get_dim_size(0, 1) - 5;
  for (int k = 0; k < 2; k++)
    for (int j = 0; j < 3; j++)
      for (int i = 0; i < 5; i++) {
        const int5 c = {zero, i, j, k, 0};
        v_f32_st_tnsr(c, out0, v_f32_ld_tnsr_b(c, in0));
      }

  const unsigned s[9] = {s0, s1, s2, s3, s4, s5, s6, s7, s8};
  for (int n = 0; n < 9; n++) {
    set_tensor_last_dim(1, s[n] >> 8);
    transpose_tensor_2_dims(1, s[n] & 0xf, (s[n] >> 4) & 0xf);
    for (unsigned d = 0; d < 5; d++)
      PUT(get_dim_size(1, d));
    for (unsigned d = 0; d < 5; d++)
      PUT(get_dim_stride(1, d));
    PUT(get_tensor_last_dim(1));
    PUT(get_tensor_config(1));
  }
}
