// s_u64_div (tpc-int64.h) where Habana's library is exact: quotients below
// 2^40. From about 2^41 on Habana's quotients can be wrong (2^63 / 1 =
// 0x7fffffffffe00001, 0x30d4f300823 / 1 = 0x30d4f300822); the fork's are
// exact, see tpc/README.md. Also division by 0 (1 for 0 / 0, all ones
// otherwise, as Habana's), x < y, x == y, exact multiples, divisors around
// 2^32, and the income where the predicate is off. Each quotient takes two
// elements, low word first.
//  - 0-127: 64 random pairs, the divisor above 2^32 (quotients below 2^32);
//  - 128-255: 64 random pairs, the dividend below 2^40, the divisor 1 to
//    2^32 - 1;
//  - 256-319: edge pairs.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 256 range=-2147483648,2147483647
// DIFFTEST: out i32 320
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 1

#define PUT(q)                                                                 \
  do {                                                                         \
    ulong q_ = (q);                                                            \
    c[0] = k++;                                                                \
    s_i32_st_g((__global int *)gen_addr(c, out, 0, 0, 1, 0), (int)q_);         \
    c[0] = k++;                                                                \
    s_i32_st_g((__global int *)gen_addr(c, out, 0, 0, 1, 0), (int)(q_ >> 32)); \
  } while (0)

void main(tensor in, tensor out, int zero, int on_arg) {
  const bool on = on_arg;
  int5 c = {0, 0, 0, 0, 0};
  int k = 0;
  unsigned w[256];
  for (int i = 0; i < 256; i++) {
    int5 r = {i, 0, 0, 0, 0};
    w[i] = s_i32_ld_g((__global int *)gen_addr(r, in, 0, 0, 1, 0), 0, 0, 1, 0);
  }

  for (int i = 0; i < 64; i++) {
    ulong x = ((ulong)w[4 * i] << 32) | w[4 * i + 1];
    ulong y = ((ulong)(w[4 * i + 2] >> (w[4 * i + 3] & 31) | 1) << 32) |
              w[4 * i + 3];
    PUT(s_u64_div(x, y, 0, 0, on, 0));
  }
  for (int i = 0; i < 64; i++) {
    ulong x = (((ulong)w[4 * i + 1] << 32) | w[4 * i + 2]) >> 24;
    ulong y = (w[4 * i] >> (w[4 * i + 3] & 31)) | 1;
    PUT(s_u64_div(x, y, 0, 0, on, 0));
  }

  const ulong z = (ulong)zero;
  const ulong e[8] = {z, z + 1, z + 0xffffffffUL, z + 0x100000000UL,
                      z + 0x100000001UL, z + 0xffffffffffUL,
                      z + 0x123456789abcdef0UL, z - 1};
  PUT(s_u64_div(e[0], e[0], 0, 0, on, 0));
  PUT(s_u64_div(e[1], e[0], 0, 0, on, 0));
  PUT(s_u64_div(e[7], e[0], 0, 0, on, 0));
  PUT(s_u64_div(e[5], e[1], 0, 0, on, 0));
  PUT(s_u64_div(e[2], e[3], 0, 0, on, 0));
  PUT(s_u64_div(e[3], e[3], 0, 0, on, 0));
  PUT(s_u64_div(e[7], e[3], 0, 0, on, 0));
  PUT(s_u64_div(e[7], e[4], 0, 0, on, 0));
  PUT(s_u64_div(e[7], e[2], 0, 0, on, 0));
  PUT(s_u64_div(e[6], e[4], 0, 0, on, 0));
  PUT(s_u64_div(e[6], e[6], 0, 0, on, 0));
  PUT(s_u64_div(e[6] - 1, e[6], 0, 0, on, 0));
  PUT(s_u64_div(e[4] * 0xfffffUL, e[4], 0, 0, on, 0));
  PUT(s_u64_div(e[5], e[2], 0, 0, on, 0));
  PUT(s_u64_div(e[7], e[6], 0, 0, on, 0));
  PUT(s_u64_div(e[5] + 0xfffffUL, 0xfffffUL, 0, 0, on, 0));
  // The predicate off, or inverted: the income.
  PUT(s_u64_div(e[6], e[4], 0, e[6], !on, 0));
  PUT(s_u64_div(e[6], e[4], 0, e[5], on, 1));
  PUT(s_u64_div(e[7], e[0], 0, 42, !on, 0));
  PUT(s_u64_div(e[6], e[3], 0, 42, !on, 1));
  for (int i = 0; i < 12; i++)
    PUT(s_u64_div(e[(i * 3) % 8] >> 20, e[(i * 5 + 1) % 8] >> 12, 0, 0, on, 0));
}
