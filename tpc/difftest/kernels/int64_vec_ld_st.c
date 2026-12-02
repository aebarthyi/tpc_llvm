// The loads and stores of tpc-int64.h on 32 longs, in tensors of 32-bit
// words (two per long, low first; ndx[0] counts longs): ld_tnsr (_b, _vb),
// ld_tnsr_partial (_b, _vb) with several sizes and offsets, st_tnsr, and
// ld_g_b, which loads one long into every element. Each with the predicate
// on, off (the income; a store writes nothing, the output keeps its fill)
// and inverted by the polarity; the _vb loads with a random predicate.
//  - out0 rows 0-2: ld_g_b of the long at words 5 and 6 of row 2;
//  - out0 rows 3-35: ld_tnsr at longs 0, 16 and 32 of rows 0 to 3, then
//    the partial loads;
//  - out1: stores at longs 0, 32 and 64 of rows 0 to 3.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 128 4
// DIFFTEST: in  u8 256
// DIFFTEST: out i32 64 36
// DIFFTEST: out i32 192 4
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0x5a5a5a5a

#define ROW(v) (o[1] = row++, v_i32_st_tnsr(o, out, (int64)(v), 0, 1, 0))
#define AT(x, y) (n[0] = (x), n[1] = (y), n)

void main(tensor in, tensor bits, tensor out, tensor st, int on_arg,
          int off_arg, unsigned fill) {
  const bool on = on_arg, off = off_arg;
  int5 c = 0, n = 0, o = 0;
  int row = 0;
  const ull32 inc = v_u64_const_b((ull32)0, fill, ~fill);
  const bool32 pr = to_bool32(v_u8_cmp_grt_b(v_u8_ld_tnsr_b(c, bits, 0, 0, 1, 0), 127, 0, (bool256){0}, 1, 0));

  c[0] = 5;
  c[1] = 2;
  ROW(v_i64_ld_g_b(gen_addr(c, in, 0, 0, 1, 0), 0, (ll32)inc, on));
  ROW(v_u64_ld_g_b(gen_addr(c, in, 0, 0, 1, 0), 0, inc, on));
  ROW(v_u64_ld_g_b(gen_addr(c, in, 0, 0, 1, 0), 0, inc, off));

  ROW(v_i64_ld_tnsr_b(AT(0, 0), in, 0, (ll32)inc, on, 0));
  ROW(v_u64_ld_tnsr_b(AT(32, 0), in, 0, inc, on, 0));
  ROW(v_i64_ld_tnsr_b(AT(0, 1), in, 0, (ll32)inc, off, 0));
  ROW(v_u64_ld_tnsr_b(AT(32, 1), in, 0, inc, off, 1));
  ROW(v_i64_ld_tnsr_vb(AT(0, 2), in, 0, (ll32)inc, pr, 0));
  ROW(v_u64_ld_tnsr_vb(AT(32, 2), in, 0, inc, pr, 1));
  ROW(v_u64_ld_tnsr_vb(AT(16, 3), in, 0, inc, pr, 0));

#define PARTIAL(Y, SZ, OF, POL)                                                  \
  ROW(v_i64_ld_tnsr_partial_b(AT(0, Y), in, SZ, OF, 0, (ll32)inc, on, 0));      \
  ROW(v_u64_ld_tnsr_partial_b(AT(32, Y), in, SZ, OF, 0, inc, on, 0));           \
  ROW(v_i64_ld_tnsr_partial_vb(AT(0, Y), in, SZ, OF, 0, (ll32)inc, pr, POL));   \
  ROW(v_u64_ld_tnsr_partial_vb(AT(32, Y), in, SZ, OF, 0, inc, pr, 0));
  PARTIAL(0, 31, 0, 0) PARTIAL(1, 0, 0, 1) PARTIAL(2, 5, 3, 0)
  PARTIAL(3, 15, 16, 1) PARTIAL(0, 30, 1, 0) PARTIAL(1, 7, 24, 1)
  ROW(v_u64_ld_tnsr_partial_b(AT(0, 1), in, 9, 2, 0, inc, off, 0));
  ROW(v_i64_ld_tnsr_partial_b(AT(0, 1), in, 9, 2, 0, (ll32)inc, off, 1));

  const ull32 a = v_u64_ld_tnsr_b(AT(0, 0), in, 0, inc, 1, 0);
  const ull32 b = v_u64_ld_tnsr_b(AT(32, 3), in, 0, inc, 1, 0);
  v_i64_st_tnsr(AT(0, 0), st, (ll32)a, 0, on, 0);
  v_u64_st_tnsr(AT(32, 0), st, b, 0, on, 0);
  v_u64_st_tnsr(AT(64, 1), st, a, 0, off, 0);
  v_i64_st_tnsr(AT(0, 2), st, (ll32)b, 0, off, 1);
  v_u64_st_tnsr(AT(32, 3), st, inc, 0, on, 0);
}
