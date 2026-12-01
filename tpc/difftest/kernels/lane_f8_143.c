// v_broadcast_element_f8_143: every N from -300 to 299, INT_MAX, INT_MIN and
// +-65536 + 5 at run time, and constant N, on distinct per-lane values (the
// lane index in the low bits, 9 * lane ^ 0x5a for 8 bits).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i8 256
// DIFFTEST: out f8_143 256 612
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 -300
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 65541
// DIFFTEST: scalar i32 -65531

#define TEST(v, n, nd) \
  v_f8_st_tnsr(c, broadcast, v_broadcast_element_f8_143(v, n)); \
  c[1]++;

void main(tensor in, tensor broadcast, int base, int big, int small, int p, int m) {
  int5 c = 0;
  // 9 * lane ^ 0x5a: a permutation of 0..255.
  const char256 lane = as_char256(read_lane_id_1b_b());
  const char256 bits = v_i8_xor_b(v_i8_add_b(v_i8_shl_b(lane, 3), lane), 0x5a);
  const minifloat256 x = __builtin_astype(bits, minifloat256);
  for (int k = 0; k < 604; k++) {
    const int n = k < 600 ? k + base : k == 600 ? big : k == 601 ? small : k == 602 ? p : m;
    TEST(x, n, n)
  }
  TEST(x, 0, 0) TEST(x, 1, 1) TEST(x, 192, 192) TEST(x, 255, 255)
  TEST(x, 256, 256) TEST(x, -1, -1) TEST(x, 300, 300) TEST(x, (int)0x80000000, (int)0x80000101)
}
