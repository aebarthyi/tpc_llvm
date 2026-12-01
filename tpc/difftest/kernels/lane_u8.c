// v_broadcast_element_u8, v_element_shift_up_u8, v_element_shift_down_u8,
// v_element_shift_xor_u8: every N from -300 to 299, INT_MAX, INT_MIN and
// +-65536 + 5 at run time, and constant N, on distinct per-lane values (the
// lane index in the low bits, 9 * lane ^ 0x5a for 8 bits). shift_down at
// INT_MIN + 257 instead of INT_MIN (Habana's result there depends on -O).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i8 256
// DIFFTEST: out u8 256 612
// DIFFTEST: out u8 256 612
// DIFFTEST: out u8 256 612
// DIFFTEST: out u8 256 612
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 -300
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 65541
// DIFFTEST: scalar i32 -65531
// DIFFTEST: scalar i32 -2147483391

#define TEST(v, n, nd) \
  v_u8_st_tnsr(c, broadcast, v_broadcast_element_u8(v, n)); \
  v_u8_st_tnsr(c, up, v_element_shift_up_u8(v, n)); \
  v_u8_st_tnsr(c, down, v_element_shift_down_u8(v, nd)); \
  v_u8_st_tnsr(c, xor, v_element_shift_xor_u8(v, n)); \
  c[1]++;

void main(tensor in, tensor broadcast, tensor up, tensor down, tensor xor, int base, int big, int small, int p, int m, int small_down) {
  int5 c = 0;
  // 9 * lane ^ 0x5a: a permutation of 0..255.
  const char256 lane = as_char256(read_lane_id_1b_b());
  const char256 bits = v_i8_xor_b(v_i8_add_b(v_i8_shl_b(lane, 3), lane), 0x5a);
  const uchar256 x = __builtin_astype(bits, uchar256);
  for (int k = 0; k < 604; k++) {
    const int n = k < 600 ? k + base : k == 600 ? big : k == 601 ? small : k == 602 ? p : m;
    TEST(x, n, k == 601 ? small_down : n)
  }
  TEST(x, 0, 0) TEST(x, 1, 1) TEST(x, 192, 192) TEST(x, 255, 255)
  TEST(x, 256, 256) TEST(x, -1, -1) TEST(x, 300, 300) TEST(x, (int)0x80000000, (int)0x80000101)
}
