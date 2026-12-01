// v_broadcast_element_u16, v_element_shift_up_u16, v_element_shift_down_u16,
// v_element_shift_xor_u16: every N from -300 to 299, INT_MAX, INT_MIN and
// +-65536 + 5 at run time, and constant N, on distinct per-lane values (the
// lane index in the low bits, random bits above). shift_down at INT_MIN + 257
// instead of INT_MIN (Habana's result there depends on -O).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i16 128
// DIFFTEST: out u16 128 612
// DIFFTEST: out u16 128 612
// DIFFTEST: out u16 128 612
// DIFFTEST: out u16 128 612
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 -300
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 65541
// DIFFTEST: scalar i32 -65531
// DIFFTEST: scalar i32 -2147483391

#define TEST(v, n, nd) \
  v_u16_st_tnsr(c, broadcast, v_broadcast_element_u16(v, n)); \
  v_u16_st_tnsr(c, up, v_element_shift_up_u16(v, n)); \
  v_u16_st_tnsr(c, down, v_element_shift_down_u16(v, nd)); \
  v_u16_st_tnsr(c, xor, v_element_shift_xor_u16(v, n)); \
  c[1]++;

void main(tensor in, tensor broadcast, tensor up, tensor down, tensor xor, int base, int big, int small, int p, int m, int small_down) {
  int5 c = 0;
  const short128 lane = as_short128(read_lane_id_2b_b());
  const short128 bits = v_i16_or_b(v_i16_and_b(v_i16_ld_tnsr_b(c, in), (short)~0xff), lane);
  const ushort128 x = __builtin_astype(bits, ushort128);
  for (int k = 0; k < 604; k++) {
    const int n = k < 600 ? k + base : k == 600 ? big : k == 601 ? small : k == 602 ? p : m;
    TEST(x, n, k == 601 ? small_down : n)
  }
  TEST(x, 0, 0) TEST(x, 1, 1) TEST(x, 96, 96) TEST(x, 127, 127)
  TEST(x, 128, 128) TEST(x, -1, -1) TEST(x, 200, 200) TEST(x, (int)0x80000000, (int)0x80000101)
}
