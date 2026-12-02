// s_i64/s_u64_ld_g_b and s_i64/s_u64_st_g_emulate (tpc-int64.h): a long in
// global memory as two 32-bit words, low first. The load's first word steps
// the address by the switches' increment (SW_INC_4 when there is none), and
// the second word is read there. Where the predicate is off, the load gives
// the income and the store writes nothing (the output keeps its fill).
//  - out0 rows 0-15: loads at element 8 * i of the input with each switch
//    and predicate case, low word then high word;
//  - out1: stores of four values at elements 0, 2, 4, ..., the predicate
//    on, off, and inverted by the polarity.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 range=-2147483648,2147483647
// DIFFTEST: out i32 64 16
// DIFFTEST: out i32 32
// DIFFTEST: scalar i32 0x9abcdef0
// DIFFTEST: scalar i32 0x12345678
// DIFFTEST: scalar i32 1

#define ROW(v)                                                                 \
  do {                                                                         \
    ulong v_ = (ulong)(v);                                                     \
    v_i32_st_tnsr(o, out0, (int)v_);                                           \
    o[1]++;                                                                    \
    v_i32_st_tnsr(o, out0, (int)(v_ >> 32));                                   \
    o[1]++;                                                                    \
  } while (0)
#define AT(t, i) (c[0] = (i), gen_addr(c, t, 0, 0, 1, 0))

void main(tensor in, tensor out0, tensor out1, long income, int on_arg) {
  const bool on = on_arg;
  int5 c = {0, 0, 0, 0, 0};
  int5 o = {0, 0, 0, 0, 0};

  ROW(s_i64_ld_g_b(AT(in, 0), 0, income, on, 0));
  ROW(s_u64_ld_g_b(AT(in, 8), 0, income, on, 0));
  ROW(s_i64_ld_g_b(AT(in, 16), SW_INC_1, income, on, 0));
  ROW(s_u64_ld_g_b(AT(in, 24), SW_INC_2, income, on, 0));
  ROW(s_i64_ld_g_b(AT(in, 32), SW_INC_8, income, on, 0));
  ROW(s_i64_ld_g_b(AT(in, 40), 0, income, !on, 0));
  ROW(s_u64_ld_g_b(AT(in, 48), 0, income, on, 1));
  ROW(s_i64_ld_g_b(AT(in, 56), SW_INC_4, income, !on, 1));

  s_i64_st_g_emulate(AT(out1, 0), income, 0, on, 0);
  s_u64_st_g_emulate(AT(out1, 2), (ulong)income + 1, 0, on, 0);
  s_i64_st_g_emulate(AT(out1, 4), ~income, 0, !on, 0);
  s_u64_st_g_emulate(AT(out1, 6), 0x0123456789abcdefUL, 0, on, 1);
  s_i64_st_g_emulate(AT(out1, 8), -income, SW_INC_1, !on, 1);
  s_u64_st_g_emulate(AT(out1, 10), (ulong)income << 13, SW_INC_8, on, 0);
}
