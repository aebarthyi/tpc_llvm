// Two arrays in local memory exchanged through a third, vectors and scalars:
// three copies of constant size that the next turn reads back. There is no
// array moved by one place (x[j] = x[j + 1]) here: Habana's compiler gives
// wrong values for that from -O2 on.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  i32 64 32
// DIFFTEST: out i32 64 12
// DIFFTEST: out i32 1 12
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 3

void main(tensor in, tensor vectors, tensor scalars, int k) {
  int64 a[8], b[8], s[8];
  int x[16], y[16], z[16];
  int5 c = {0, 0, 0, 0, 0};
  for (int j = 0; j < 8; j++) {
    c[1] = j;
    a[j] = v_i32_ld_tnsr_b(c, in);
    c[1] = j + 8;
    b[j] = v_i32_ld_tnsr_b(c, in);
  }
  for (int j = 0; j < 16; j++) {
    c[1] = j;
    x[j] = s_i32_ld_g(gen_addr(c, in));
    c[1] = j + 16;
    y[j] = s_i32_ld_g(gen_addr(c, in));
  }
  for (int t = 0; t < 12; t++) {
    c[1] = t;
    v_i32_st_tnsr(c, vectors, a[(k + t) & 7] ^ (b[t & 7] << 1));
    for (int j = 0; j < 8; j++) s[j] = a[j];
    for (int j = 0; j < 8; j++) a[j] = b[j];
    for (int j = 0; j < 8; j++) b[j] = s[j];
    a[t & 7] += 1;

    s_i32_st_g(gen_addr(c, scalars), x[(k + t) & 15] ^ (y[t] << 1));
    for (int j = 0; j < 16; j++) z[j] = x[j];
    for (int j = 0; j < 16; j++) x[j] = y[j];
    for (int j = 0; j < 16; j++) y[j] = z[j];
    x[t] += 1;
  }
}
