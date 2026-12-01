// v_broadcast_element_bf16, v_element_shift_up_bf16,
// v_element_shift_down_bf16, v_element_shift_xor_bf16: every N from -300 to
// 299, INT_MAX, INT_MIN and +-65536 + 5 at run time, and constant N, on
// distinct per-lane values (the lane index in the low bits, random bits
// above). shift_down at INT_MIN + 257 instead of INT_MIN (Habana's result
// there depends on -O). Then N from -1 to 128 on NaN, infinities, zeros and
// denormals.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i16 128
// DIFFTEST: out bf16 128 742
// DIFFTEST: out bf16 128 742
// DIFFTEST: out bf16 128 742
// DIFFTEST: out bf16 128 742
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 -300
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 65541
// DIFFTEST: scalar i32 -65531
// DIFFTEST: scalar i32 -2147483391

#define TEST(v, n, nd) \
  v_bf16_st_tnsr(c, broadcast, v_broadcast_element_bf16(v, n)); \
  v_bf16_st_tnsr(c, up, v_element_shift_up_bf16(v, n)); \
  v_bf16_st_tnsr(c, down, v_element_shift_down_bf16(v, nd)); \
  v_bf16_st_tnsr(c, xor, v_element_shift_xor_bf16(v, n)); \
  c[1]++;

void main(tensor in, tensor broadcast, tensor up, tensor down, tensor xor, int base, int big, int small, int p, int m, int small_down) {
  int5 c = 0;
  const short128 lane = as_short128(read_lane_id_2b_b());
  const short128 bits = v_i16_or_b(v_i16_and_b(v_i16_ld_tnsr_b(c, in), (short)~0xff), lane);
  const bfloat128 x = __builtin_astype(bits, bfloat128);
  for (int k = 0; k < 604; k++) {
    const int n = k < 600 ? k + base : k == 600 ? big : k == 601 ? small : k == 602 ? p : m;
    TEST(x, n, k == 601 ? small_down : n)
  }
  TEST(x, 0, 0) TEST(x, 1, 1) TEST(x, 96, 96) TEST(x, 127, 127)
  TEST(x, 128, 128) TEST(x, -1, -1) TEST(x, 200, 200) TEST(x, (int)0x80000000, (int)0x80000101)
  // Odd lanes: all-ones exponent (infinities at lanes 1 and 3, NaN above);
  // even lanes: zero exponent (zeros at 0 and 2, denormals above); sign
  // from lane bit 1, mantissa lane / 4.
  short128 s = v_i16_shr_b(lane, 2);
  const bool128 odd = v_i16_cmp_eq_b(v_i16_and_b(lane, 1), 1, 0, (bool128){0});
  const bool128 neg = v_i16_cmp_eq_b(v_i16_and_b(lane, 2), 2, 0, (bool128){0});
  s = v_i16_or_vb(s, 0x7f80, 0, s, odd);
  s = v_i16_or_vb(s, (short)0x8000, 0, s, neg);
  const bfloat128 y = __builtin_astype(s, bfloat128);
  for (int n = -1; n <= 128; n++) {
    TEST(y, n, n)
  }
}
