// s_i64_* and s_u64_* (tpc-int64.h): add, sub, mul, min, max, abs, logic,
// moves and the twelve compares, on every pair of twelve values: four edge
// values from the arguments (-1, INT64_MIN, 0x00000001_7fffffff,
// 0x12345678_9abcdef0) and eight random ones from the tensor. Each function
// runs with the predicate on, off (the income is returned) and inverted by
// the polarity; its results are hashed into one row pair (low word, high
// word). Rows 0-47: one result per function on the edge values, unhashed;
// rows 48-77: the hashes; rows 78-107: the values as read and the arguments.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 range=-2147483648,2147483647
// DIFFTEST: out i32 64 108
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x00000000
// DIFFTEST: scalar i32 0x80000000
// DIFFTEST: scalar i32 0x7fffffff
// DIFFTEST: scalar i32 0x00000001
// DIFFTEST: scalar i32 0x9abcdef0
// DIFFTEST: scalar i32 0x12345678
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 12

#define OUT(x)                                                                 \
  do {                                                                         \
    ulong v_ = (ulong)(x);                                                     \
    v_i32_st_tnsr(o, out, (int)v_);                                            \
    o[1]++;                                                                    \
    v_i32_st_tnsr(o, out, (int)(v_ >> 32));                                    \
    o[1]++;                                                                    \
  } while (0)

#define MIX(h, x) (((h) ^ (ulong)(x)) * 0x100000001b3UL)

// The three predicate cases of a binary function: on, off, inverted.
#define BIN(h, F, T, x, y, inc)                                                \
  h = MIX(h, F((T)(x), (T)(y), 0, (T)(inc), on, 0));                          \
  h = MIX(h, F((T)(x), (T)(y), 0, (T)(inc), off, 0));                         \
  h = MIX(h, F((T)(x), (T)(y), 0, (T)(inc), off, 1))
#define UN(h, F, T, x, inc)                                                    \
  h = MIX(h, F((T)(x), 0, (T)(inc), on, 0));                                   \
  h = MIX(h, F((T)(x), 0, (T)(inc), off, 0));                                  \
  h = MIX(h, F((T)(x), 0, (T)(inc), on, 1))
#define CMP(h, F, T, x, y, bit)                                                \
  h = MIX(h, F((T)(x), (T)(y), 0, 0, on, 0) << (bit) |                     \
                 F((T)(x), (T)(y), 0, 1, off, 0) << ((bit) + 1) |            \
                 F((T)(x), (T)(y), 0, 0, off, 1) << ((bit) + 2))

void main(tensor in, tensor out, long a, long b, long c, long d, int on_arg,
          int off_arg, int n) {
  int5 o = {0, 0, 0, 0, 0};
  const bool on = on_arg, off = off_arg;

  long vals[12];
  vals[0] = a;
  vals[1] = b;
  vals[2] = c;
  vals[3] = d;
  int5 r = {0, 0, 0, 0, 0};
  for (int i = 0; i < 8; i++) {
    r[0] = 2 * i;
    int lo = s_i32_ld_g((__global int *)gen_addr(r, in, 0, 0, 1, 0), 0, 0, 1, 0);
    r[0] = 2 * i + 1;
    int hi = s_i32_ld_g((__global int *)gen_addr(r, in, 0, 0, 1, 0), 0, 0, 1, 0);
    vals[4 + i] = (long)(((ulong)(unsigned)hi << 32) | (unsigned)lo);
  }

  // Rows 0-47.
  OUT(s_i64_add(a, b, 0, 7, on, 0));
  OUT(s_u64_add(a, c, 0, 7, on, 0));
  OUT(s_i64_sub(b, d, 0, 7, on, 0));
  OUT(s_u64_sub(c, d, 0, 7, on, 0));
  OUT(s_i64_mul(c, d, 0, 7, on, 0));
  OUT(s_u64_mul(a, a, 0, 7, on, 0));
  OUT(s_i64_min(b, d, 0, 7, on, 0));
  OUT(s_u64_min(b, d, 0, 7, on, 0));
  OUT(s_i64_max(a, c, 0, 7, on, 0));
  OUT(s_u64_max(a, c, 0, 7, on, 0));
  OUT(s_i64_abs(b, 0, 7, on, 0));
  OUT(s_i64_abs(a, 0, 7, on, 0));
  OUT(s_i64_and(c, d, 0, 7, on, 0));
  OUT(s_i64_or(c, d, 0, 7, on, 0));
  OUT(s_i64_xor(c, d, 0, 7, on, 0));
  OUT(s_i64_not(d, 0, 7, on, 0));
  OUT(s_i64_mov(d, 0, 7, off, 0));
  OUT(s_u64_mov(d, 0, 7, on, 0));
  OUT(s_i64_cmp_less(b, a, 0, 0, on, 0) | s_u64_cmp_less(b, a, 0, 0, on, 0) << 1 |
      s_i64_cmp_geq(c, d, 0, 0, on, 0) << 2 | s_u64_cmp_grt(a, b, 0, 0, on, 0) << 3);
  OUT(s_i64_cmp_eq(a, a, 0, 0, on, 0) | s_u64_cmp_neq(a, b, 0, 0, on, 0) << 1 |
      s_i64_cmp_leq(d, c, 0, 0, on, 0) << 2 | s_u64_cmp_leq(d, c, 0, 0, on, 0) << 3);
  OUT(s_i64_add(c, d, 0, a, off, 0));
  OUT(s_u64_sub(c, d, 0, b, on, 1));
  OUT(s_i64_mul(d, d, 0, c, off, 1));
  OUT(s_u64_max(b, c, 0, d, off, 0));

  // Rows 48-107: hashes over all pairs of the n values.
  ulong hadd = 0, hsub = 0, hmul = 0, hmin = 0, hmax = 0, hun = 0, hlog = 0;
  ulong hcmp = 0, hucmp = 0, hadd_u = 0, hsub_u = 0, hmul_u = 0, hmin_u = 0;
  ulong hmax_u = 0, hmov_u = 0;
  for (int i = 0; i < n; i++) {
    UN(hun, s_i64_abs, long, vals[i], vals[(i + 1) % n]);
    UN(hun, s_i64_not, long, vals[i], vals[(i + 3) % n]);
    UN(hun, s_i64_mov, long, vals[i], vals[(i + 5) % n]);
    UN(hmov_u, s_u64_mov, ulong, vals[i], vals[(i + 7) % n]);
    for (int j = 0; j < n; j++) {
      long x = vals[i], y = vals[j], inc = vals[(i + j) % n];
      BIN(hadd, s_i64_add, long, x, y, inc);
      BIN(hsub, s_i64_sub, long, x, y, inc);
      BIN(hmul, s_i64_mul, long, x, y, inc);
      BIN(hmin, s_i64_min, long, x, y, inc);
      BIN(hmax, s_i64_max, long, x, y, inc);
      BIN(hadd_u, s_u64_add, ulong, x, y, inc);
      BIN(hsub_u, s_u64_sub, ulong, x, y, inc);
      BIN(hmul_u, s_u64_mul, ulong, x, y, inc);
      BIN(hmin_u, s_u64_min, ulong, x, y, inc);
      BIN(hmax_u, s_u64_max, ulong, x, y, inc);
      BIN(hlog, s_i64_and, long, x, y, inc);
      BIN(hlog, s_i64_or, long, x, y, inc);
      BIN(hlog, s_i64_xor, long, x, y, inc);
      CMP(hcmp, s_i64_cmp_eq, long, x, y, 0);
      CMP(hcmp, s_i64_cmp_neq, long, x, y, 3);
      CMP(hcmp, s_i64_cmp_less, long, x, y, 6);
      CMP(hcmp, s_i64_cmp_leq, long, x, y, 9);
      CMP(hcmp, s_i64_cmp_grt, long, x, y, 12);
      CMP(hcmp, s_i64_cmp_geq, long, x, y, 15);
      CMP(hucmp, s_u64_cmp_eq, ulong, x, y, 0);
      CMP(hucmp, s_u64_cmp_neq, ulong, x, y, 3);
      CMP(hucmp, s_u64_cmp_less, ulong, x, y, 6);
      CMP(hucmp, s_u64_cmp_leq, ulong, x, y, 9);
      CMP(hucmp, s_u64_cmp_grt, ulong, x, y, 12);
      CMP(hucmp, s_u64_cmp_geq, ulong, x, y, 15);
    }
  }
  OUT(hadd);
  OUT(hsub);
  OUT(hmul);
  OUT(hmin);
  OUT(hmax);
  OUT(hun);
  OUT(hlog);
  OUT(hcmp);
  OUT(hucmp);
  OUT(hadd_u);
  OUT(hsub_u);
  OUT(hmul_u);
  OUT(hmin_u);
  OUT(hmax_u);
  OUT(hmov_u);
  // The values as read, for reference.
  for (int i = 0; i < 12; i++)
    OUT(vals[i]);
  OUT(n);
  OUT(on_arg);
  OUT(off_arg);
}
