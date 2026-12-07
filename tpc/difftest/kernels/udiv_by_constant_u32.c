// Unsigned quotients and remainders by constants, among them the ones whose
// magic number has 33 bits (7, 19, 21, 27, 31, 35, 4095). Column i shifts its
// input right by i, so small values occur too.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  u32 32 4
// DIFFTEST: out u32 32 4 9
// DIFFTEST: out u32 32 4 9
// DIFFTEST: index-space 32 4

#define DIV(K, C)                                                              \
  c[2] = K;                                                                    \
  s_u32_st_g(gen_addr(c, quot), x / C##u);                                     \
  s_u32_st_g(gen_addr(c, rem), x % C##u);

void main(tensor a, tensor quot, tensor rem) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int j = start[1]; j < end[1]; j++)
    for (int i = start[0]; i < end[0]; i++) {
      int5 c = {i, j, 0, 0, 0};
      unsigned x = s_u32_ld_g(gen_addr(c, a)) >> i;
      DIV(0, 3) DIV(1, 7) DIV(2, 10) DIV(3, 14) DIV(4, 19)
      DIV(5, 21) DIV(6, 31) DIV(7, 4095) DIV(8, 2147483649)
    }
}
