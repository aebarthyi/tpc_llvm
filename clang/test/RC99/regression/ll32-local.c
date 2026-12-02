// RUN: %tpc_clang -march=gaudi2 -O0 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s --check-prefix=O2

// A vector of 32 longs in a local variable, an array and a loop: vector
// local memory at -O0 (the globalizer asserted on <32 x i64> before; Habana's
// compiler crashes), a vector register at -O2. ll32 constants whose words
// differ become a select on the lane number.

void main(tensor t, int n) {
  int5 c = 0;
  ll32 buf[2];
  ll32 acc = (ll32)v_i32_ld_tnsr_b(c, t, 0, 0, 1, 0);
  for (int i = 0; i < n; i++) {
    buf[i & 1] = acc;
    acc = (ll32)((int64)acc + (int64)buf[(i + 1) & 1]);
  }
  const ll32 k = 0x100000002L;
  acc = n > 3 ? acc : k;
  v_i32_st_tnsr(c, t, (int64)acc, 0, 1, 0);
}

// CHECK-LABEL: main:
// CHECK:       READ {{.*}}V_LANE_ID_32
// CHECK:       sel_eq.i32
// CHECK:       st_l_v
// CHECK:       ld_l_v
// CHECK:       st_tnsr

// O2-LABEL:    main:
// O2-NOT:      st_l_v
// O2:          READ {{.*}}V_LANE_ID_32
// O2:          sel_eq.i32
// O2:          st_tnsr
