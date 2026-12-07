// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o /dev/null -mllvm -print-after=finalize-isel 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DSCALAR %s -o - | FileCheck --check-prefix=SCALAR %s

// Two arrays exchanged through a third: three memcpys of constant size in
// vector local memory. Every load of an expanded memcpy had the memory operand
// of the first one, so the scheduler took it as independent of the store that
// wrote its value and moved it above that store.

// No load at an address other than 0 may claim to read the start of a.
// CHECK-NOT: LD_L_Vvip {{[1-9][0-9]*}}, {{.*}} from `ptr addrspace(2) null`, align
// CHECK:     LD_L_Vvip 256, {{.*}} from `ptr addrspace(2) null` + 256
// CHECK-NOT: LD_L_Vvip {{[1-9][0-9]*}}, {{.*}} from `ptr addrspace(2) null`, align

// The same with ints, 16 bytes a copy: the pieces were 64-bit stores, which
// could not be selected.
// SCALAR: st_l

#ifdef SCALAR
void main(tensor in, tensor out, int n, int k) {
  int a[4], b[4], s[4];
  for (int j = 0; j < 4; j++) {
    int5 c = {j, 0, 0, 0, 0};
    a[j] = s_i32_ld_g(gen_addr(c, in));
    c[0] = j + 4;
    b[j] = s_i32_ld_g(gen_addr(c, in));
  }
  for (int t = 0; t < n; t++) {
    int5 c = {t, 0, 0, 0, 0};
    s_i32_st_g(gen_addr(c, out), a[(k + t) & 3] + b[t & 3] * 2);
    for (int j = 0; j < 4; j++) s[j] = a[j];
    for (int j = 0; j < 4; j++) a[j] = b[j];
    for (int j = 0; j < 4; j++) b[j] = s[j];
    a[t & 3] += 1;
  }
}
#else
void main(tensor in, tensor out, int n, int k) {
  float64 a[4], b[4], s[4];
  for (int j = 0; j < 4; j++) {
    int5 c = {0, j, 0, 0, 0};
    a[j] = v_f32_ld_tnsr_b(c, in);
    c[1] = j + 4;
    b[j] = v_f32_ld_tnsr_b(c, in);
  }
  for (int t = 0; t < n; t++) {
    int5 c = {0, t, 0, 0, 0};
    v_f32_st_tnsr(c, out, a[(k + t) & 3] + b[t & 3] * 2.0f);
    for (int j = 0; j < 4; j++) s[j] = a[j];
    for (int j = 0; j < 4; j++) a[j] = b[j];
    for (int j = 0; j < 4; j++) b[j] = s[j];
    a[t & 3] += 1.0f;
  }
}
#endif
