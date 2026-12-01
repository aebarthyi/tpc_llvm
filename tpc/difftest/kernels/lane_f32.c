// v_element_shift_down_f32, v_element_shift_xor_f32: every N from -300 to 299,
// INT_MAX, INT_MIN and +-65536 + 5 at run time, and constant N, on distinct
// per-lane values (the lane index in the low bits, random bits above).
// shift_down at INT_MIN + 257 instead of INT_MIN (Habana's result there
// depends on -O). Then N from -1 to 64 on NaN, infinities, zeros and
// denormals.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64
// DIFFTEST: out f32 64 678
// DIFFTEST: out f32 64 678
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 -300
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 65541
// DIFFTEST: scalar i32 -65531
// DIFFTEST: scalar i32 -2147483391

#define TEST(v, n, nd) \
  v_f32_st_tnsr(c, down, v_element_shift_down_f32(v, nd)); \
  v_f32_st_tnsr(c, xor, v_element_shift_xor_f32(v, n)); \
  c[1]++;

void main(tensor in, tensor down, tensor xor, int base, int big, int small, int p, int m, int small_down) {
  int5 c = 0;
  const int64 lane = as_int64(read_lane_id_4b_b());
  const int64 bits = v_i32_or_b(v_i32_and_b(v_i32_ld_tnsr_b(c, in), ~0xff), lane);
  const float64 x = __builtin_astype(bits, float64);
  for (int k = 0; k < 604; k++) {
    const int n = k < 600 ? k + base : k == 600 ? big : k == 601 ? small : k == 602 ? p : m;
    TEST(x, n, k == 601 ? small_down : n)
  }
  TEST(x, 0, 0) TEST(x, 1, 1) TEST(x, 48, 48) TEST(x, 63, 63)
  TEST(x, 64, 64) TEST(x, -1, -1) TEST(x, 100, 100) TEST(x, (int)0x80000000, (int)0x80000101)
  // Odd lanes: all-ones exponent (infinities at lanes 1 and 3, NaN above);
  // even lanes: zero exponent (zeros at 0 and 2, denormals above); sign
  // from lane bit 1, mantissa lane / 4.
  int64 s = v_i32_shr_b(lane, 2);
  const bool64 odd = v_i32_cmp_eq_b(v_i32_and_b(lane, 1), 1, 0, (bool64){0});
  const bool64 neg = v_i32_cmp_eq_b(v_i32_and_b(lane, 2), 2, 0, (bool64){0});
  s = v_i32_or_vb(s, 0x7f800000, 0, s, odd);
  s = v_i32_or_vb(s, (int)0x80000000, 0, s, neg);
  const float64 y = __builtin_astype(s, float64);
  for (int n = -1; n <= 64; n++) {
    TEST(y, n, n)
  }
}
