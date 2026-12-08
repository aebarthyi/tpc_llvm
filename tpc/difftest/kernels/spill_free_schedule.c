// Loops whose copies overlap so far that they need a few more vector registers
// than there are, which are scheduled again to fit: with 14 rows the first try
// is taken, with 15 the second, and with 20 the first schedule is put back.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 128 80 3
// DIFFTEST: in  u8 256 20
// DIFFTEST: out f32 128 80 3
// DIFFTEST: index-space 1 4

#define UPDATE(ROWS, OUT)                                                      \
  {                                                                            \
    uchar256 pick[ROWS];                                                       \
    int5 p = {0, 0, 0, 0, 0};                                                  \
    _Pragma("unroll") for (int j = 0; j < ROWS; j++) {                         \
      p[1] = j;                                                                \
      pick[j] = v_u8_ld_tnsr_b(p, index);                                      \
    }                                                                          \
    int5 c = {0, 0, 1, 0, 0};                                                  \
    const float64 d0 = v_f32_ld_tnsr_b(c, in);                                 \
    c[0] = 64;                                                                 \
    const float64 d1 = v_f32_ld_tnsr_b(c, in);                                 \
    for (int g = start[1]; g < end[1]; g++) {                                  \
      int5 kc = {0, g, 2, 0, 0};                                               \
      const float64 k = v_f32_ld_tnsr_b(kc, in);                               \
      kc[0] = 64;                                                              \
      const float64 e = v_f32_ld_tnsr_b(kc, in);                               \
      _Pragma("unroll") for (int j = 0; j < ROWS; j++) {                       \
        const float64 kj = v_f32_shuffle_b(k, pick[j], 0, k);                  \
        const float64 ej = v_f32_shuffle_b(e, pick[j], 0, e);                  \
        int5 x = {0, g * ROWS + j, 0, 0, 0}, o = {0, g * ROWS + j, OUT, 0, 0}; \
        const float64 x0 = v_f32_ld_tnsr_b(x, in);                             \
        v_f32_st_tnsr(o, out, v_f32_mac_b(kj, d0, x0 * ej));                   \
        x[0] = o[0] = 64;                                                      \
        const float64 x1 = v_f32_ld_tnsr_b(x, in);                             \
        v_f32_st_tnsr(o, out, v_f32_mac_b(kj, d1, x1 * ej));                   \
      }                                                                        \
    }                                                                          \
  }

void main(tensor in, tensor index, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  UPDATE(14, 0)
  UPDATE(15, 1)
  UPDATE(20, 2)
}
