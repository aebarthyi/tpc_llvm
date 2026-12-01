// Scalar long, 8 bytes as in Habana's compiler, on the SPU's 32-bit
// registers (TPCSplitI64): long kernel arguments (two SRFs each, low word
// first), add/sub with carry and borrow, mul, logic, shifts by constants and
// by variables, all ten compares, select, min/max/abs, rotates, sign and zero
// extensions and truncations, division and remainder by powers of 2, a switch
// on a long, and long values in local memory and in loop-carried phis.
//
// Edge values come from the arguments: a = -1, b = INT64_MIN,
// c = 0x00000001_7fffffff, d = 0x12345678_9abcdef0, shift amounts s = 37
// and t = 32, and a count n = 12 of values to combine (the four arguments and
// eight random ones from the tensor).
//
// No variable shift amount is 0: Habana's compiler then shifts the low word
// right by 32, which the hardware does not do, and ors it into the high word
// (x << 0 has the high word x.hi | x.lo). llvm/test/CodeGen/TPC/split-i64.ll
// checks the fork's code for that case.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  i32 64 range=-2147483648,2147483647
// DIFFTEST: out i32 64 104
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x00000000
// DIFFTEST: scalar i32 0x80000000
// DIFFTEST: scalar i32 0x7fffffff
// DIFFTEST: scalar i32 0x00000001
// DIFFTEST: scalar i32 0x9abcdef0
// DIFFTEST: scalar i32 0x12345678
// DIFFTEST: scalar i32 37
// DIFFTEST: scalar i32 32
// DIFFTEST: scalar i32 12

#define OUT(x)                                                                 \
  do {                                                                         \
    long v_ = (x);                                                             \
    v_i32_st_tnsr(o, out, (int)v_);                                            \
    o[1]++;                                                                    \
    v_i32_st_tnsr(o, out, (int)(v_ >> 32));                                    \
    o[1]++;                                                                    \
  } while (0)

// FNV-1a style: a 64-bit multiply and xor per value. Arithmetic that may
// wrap is done in unsigned long, so that no result depends on undefined
// behaviour that an optimizer may use.
typedef unsigned long u64;
#define MIX(h, x) (((h) ^ (u64)(x)) * 0x100000001b3UL)

void main(tensor in, tensor out, long a, long b, long c, long d, int s, int t,
          int n) {
  int5 o = {0, 0, 0, 0, 0};

  // The values, in local memory: four arguments, then eight from the tensor.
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
    vals[4 + i] = ((long)hi << 32) | (unsigned)lo;
  }

  // Each result takes two rows, its low word and its high word.
  // Rows 0-47: the edge values one by one.
  OUT((u64)a + b);
  OUT((u64)a - c);
  OUT((u64)c + c);
  OUT((u64)b - d);
  OUT(-(u64)b);
  OUT(-c);
  OUT((u64)c * d);
  OUT((u64)d * a);
  OUT(~d & c | b ^ a);
  OUT((u64)d << 32);
  OUT(d >> 33);
  OUT((u64)b >> 63);
  OUT((u64)c << 1 | d >> 63);
  OUT((u64)d << s);
  OUT(d >> s);
  OUT((u64)d >> s);
  OUT((u64)d << t | c >> t | (u64)c << (t - 1));
  OUT(((u64)d << 13) | ((u64)d >> 51));
  OUT(b / 4 + d % 16);
  OUT(a / -8 + c / 2);
  OUT((u64)d / 8 + (u64)a % 64);
  OUT((long)(short)d + (long)(unsigned char)c + (long)(unsigned)d);
  OUT((long)(int)c + (long)(char)(c >> 24));
  OUT((long)(short)(d >> 16) * (long)(int)a);

  // Rows 48-75: hashes over all pairs of the n values (12 x 12), one per
  // kind of operation.
  u64 hadd = 0, hsub = 0, hmul = 0, hlogic = 0, hshl = 0, hshr = 0, hsar = 0;
  u64 hcmp = 0, hsel = 0, hdiv = 0, hext = 0, hswitch = 0, hvar = 0;
  u64 acc = 1;
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      long x = vals[i], y = vals[j];
      int k = (int)(y & 63) | 1;
      hadd = MIX(hadd, (u64)x + y);
      hsub = MIX(hsub, (u64)x - y);
      hmul = MIX(hmul, (u64)x * y);
      hlogic = MIX(hlogic, (x & y) ^ (x | ~y));
      hshl = MIX(hshl, (u64)x << k);
      hshr = MIX(hshr, (u64)x >> k);
      hsar = MIX(hsar, x >> k);
      long cmp = (long)(x < y) | (long)(x <= y) << 1 | (long)(x > y) << 2 |
                 (long)(x >= y) << 3 | (long)(x == y) << 4 |
                 (long)(x != y) << 5 |
                 (long)((unsigned long)x < (unsigned long)y) << 6 |
                 (long)((unsigned long)x <= (unsigned long)y) << 7 |
                 (long)((unsigned long)x > (unsigned long)y) << 8 |
                 (long)((unsigned long)x >= (unsigned long)y) << 9 |
                 (long)(x < 0) << 10 | (long)(y >= 0) << 11;
      hcmp = MIX(hcmp, cmp);
      long mn = x < y ? x : y;
      long mx = (unsigned long)x > (unsigned long)y ? x : y;
      u64 ab = x < 0 ? -(u64)x : (u64)x;
      hsel = MIX(hsel, mn ^ mx ^ ab);
      hdiv = MIX(hdiv, (u64)(x / 32 + y % 8) + (u64)x / 1024);
      hext = MIX(hext, (long)(int)x + (long)(unsigned short)y +
                           (long)(signed char)(x >> 40));
      long sw;
      switch (x ^ y) {
      case 0:
        sw = 1;
        break;
      case -1:
        sw = y;
        break;
      case 0x7fffffffffffffffL:
        sw = x;
        break;
      case 1L << 40:
        sw = 3;
        break;
      default:
        sw = (u64)x + 5;
      }
      hswitch = MIX(hswitch, sw);
      // Variable amounts at and around 32: 1 to 32, 32 to 63, 2 to 62.
      int k32 = 32 - (int)(y & 31);
      hvar = MIX(hvar, ((u64)x << k32) + (y >> (k32 + 31)) +
                           ((u64)x >> (k ^ 63 | 2)));
    }
    acc = acc * vals[i] + (acc >> 7);
  }
  OUT(hadd);
  OUT(hsub);
  OUT(hmul);
  OUT(hlogic);
  OUT(hshl);
  OUT(hshr);
  OUT(hsar);
  OUT(hcmp);
  OUT(hsel);
  OUT(hdiv);
  OUT(hext);
  OUT(hswitch);
  OUT(hvar);
  OUT(acc);
  // Rows 76-103: the values as stored, and two more argument checks.
  for (int i = 0; i < 4; i++)
    OUT(vals[i]);
  for (int i = 0; i < 8; i++)
    OUT(vals[4 + i]);
  OUT((long)s << 40 | t);
  OUT((long)n * -3);
}
