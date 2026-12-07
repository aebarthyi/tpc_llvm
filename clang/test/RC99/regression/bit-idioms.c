// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O1 -S %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o /dev/null

// C that LLVM turns into generic bit operations which could not be selected:
// a switch over powers of two (ctpop and cttz; GitHub issue #5, mhc_res.c), a
// count of the bits below the top one (ctlz), rotates, byte swaps and a product
// that does not fit (umul.with.overflow).

// TPC has no jump tables, so the switch stays a chain of compares.
// CHECK-NOT: popcnt
// CHECK:     find_first.i32 set=1 start_msb
// CHECK-NOT: popcnt

void main(tensor in, tensor out, int n) {
  for (int t = 0; t < n; t++) {
    int5 a = {t, 0, 0, 0, 0}, b = {t, 1, 0, 0, 0};
    unsigned x = s_u32_ld_g(gen_addr(a, in)), y = s_u32_ld_g(gen_addr(b, in));
    unsigned r;
    switch (x) {
    case 1: r = y; break;
    case 2: r = y * 3; break;
    case 4: r = y ^ 5; break;
    case 8: r = y + 100; break;
    default: r = 77;
    }
    s_u32_st_g(gen_addr(a, out), r);

    unsigned v = x, bits = 0;
    while (v) {
      v >>= 1;
      bits++;
    }
    a[1] = 1;
    s_u32_st_g(gen_addr(a, out), bits);

    a[1] = 2;
    s_u32_st_g(gen_addr(a, out), (x << 5) | (x >> 27));
    a[1] = 3;
    s_u32_st_g(gen_addr(a, out), (x << (y & 31)) | (x >> (-y & 31)));
    a[1] = 4;
    s_u32_st_g(gen_addr(a, out), (x >> 24) | ((x >> 8) & 0xff00) |
                                     ((x << 8) & 0xff0000) | (x << 24));
    unsigned long p = (unsigned long)x * y;
    a[1] = 5;
    s_u32_st_g(gen_addr(a, out), p > 0xffffffffu ? 9 : (unsigned)p);
  }
}
