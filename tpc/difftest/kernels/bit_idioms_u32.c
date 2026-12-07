// C that LLVM turns into generic bit operations on scalars: a switch over powers
// of two (ctpop and cttz), counts of the bits up to the top one (ctlz) of a
// 32-bit and a 64-bit integer, and products that do not fit 32 bits
// (umul.with.overflow, smul.with.overflow). Column i shifts its input right by
// i, so every bit length and zero occur.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 36 4
// DIFFTEST: in  u32 36 4
// DIFFTEST: out u32 36 4 5
// DIFFTEST: index-space 36 4

void main(tensor a, tensor b, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int j = start[1]; j < end[1]; j++)
    for (int i = start[0]; i < end[0]; i++) {
      int5 c = {i, j, 0, 0, 0};
      unsigned x = s_u32_ld_g(gen_addr(c, a)), y = s_u32_ld_g(gen_addr(c, b));
      x = i < 32 ? x >> i : 0;
      unsigned r;
      switch (j & 1 ? x : 1u << (x & 7)) {
      case 1: r = y; break;
      case 2: r = y * 3; break;
      case 4: r = y ^ 5; break;
      case 8: r = y + 100; break;
      case 16: r = y - 7; break;
      default: r = 77;
      }
      s_u32_st_g(gen_addr(c, out), r);

      unsigned v = x, bits = 0;
      while (v) {
        v >>= 1;
        bits++;
      }
      c[2] = 1;
      s_u32_st_g(gen_addr(c, out), bits);

      unsigned long q = ((unsigned long)x << 32) | (j & 2 ? y : 0);
      bits = 0;
      while (q) {
        q >>= 1;
        bits++;
      }
      c[2] = 2;
      s_u32_st_g(gen_addr(c, out), bits);

      unsigned long p = (unsigned long)x * (y >> 16);
      c[2] = 3;
      s_u32_st_g(gen_addr(c, out), p > 0xffffffffu ? 9 : (unsigned)p);
      long s = (long)(int)x * ((int)y >> 16);
      c[2] = 4;
      s_u32_st_g(gen_addr(c, out), s > 2147483647l || s < -2147483648l ? 9 : (unsigned)s);
    }
}
