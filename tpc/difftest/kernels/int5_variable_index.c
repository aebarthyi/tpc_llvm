// An int5 indexed by a value known only at run time (GitHub issue #7), which
// the fork rejected ("index of vector type must be a constant integer
// expression"): dimension `dim` (a scalar) of the coordinates is set to the
// last index of the member's part of the index space.
//  - out0: the issue's form, a loop over the five dimensions.
//  - out1, out2: c[dim] read and written directly, with dim = 1 and dim = 2.
//    Habana's backend cannot select that ("Cannot select: insert_vector_elt"
//    with a variable index), so Habana's compiler (clang 14) builds the loop
//    form of out0 for them, the fork (clang 23) the direct form: a select
//    over the lanes and SET_INDX with the mask 1 << dim in a register
//    (gaudi2) or five SET_INDX under dim == lane (gaudi).
//
// Always -O2: at -O0, Habana's code stores the argument dim to local memory
// at 0x0, overwrites it with lane 0 of the coordinates and reads it back as
// the index, so its result is wrong. The fork's -O0 code is checked by the
// int5-variable-index lit test.
//
// DIFFTEST: arch gaudi2 gaudi
// DIFFTEST: in  f32 64 4 3
// DIFFTEST: out f32 64 4 3
// DIFFTEST: out f32 64 4 3
// DIFFTEST: out f32 64 4 3
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 2
// DIFFTEST: index-space 1 4 3
// DIFFTEST: cflags -O2

static int5 last_in(int5 c, int5 e, int dim) {
#if __clang_major__ >= 23
  c[dim] = e[dim] - 1;
#else
  for (int d = 0; d < 5; d++) {
    if (d == dim)
      c[d] = e[d] - 1;
  }
#endif
  return c;
}

void main(tensor in, tensor out0, tensor out1, tensor out2, int dim,
          int dim2) {
  const int5 s = get_index_space_offset();
  const int5 e = s + get_index_space_size();
  int5 c = s;
  for (int d = 0; d < 5; d++) {
    if (d == dim)
      c[d] = e[d] - 1;
  }
  v_f32_st_tnsr(s, out0, v_f32_ld_tnsr_b(c, in));
  v_f32_st_tnsr(s, out1, v_f32_ld_tnsr_b(last_in(s, e, dim), in));
  v_f32_st_tnsr(s, out2, v_f32_ld_tnsr_b(last_in(s, e, dim2), in));
}
