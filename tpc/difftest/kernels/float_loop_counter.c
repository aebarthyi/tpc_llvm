// Loops that count in floats, with a constant and with a run-time step: a
// hardware loop counts in integers, and once took the bits of the floats.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64
// DIFFTEST: out i32 64 8
// DIFFTEST: index-space 1
// DIFFTEST: scalar f32 7.5
// DIFFTEST: scalar f32 0.75
// DIFFTEST: scalar i32 5
static void put(tensor out, int row, int col, int v) {
  int5 o = {col, row, 0, 0, 0};
  s_i32_st_g(gen_addr(o, out), v);
}
void main(tensor in, tensor out, float lim, float step, int n) {
  for (int row = 0; row < 8; row++)
    for (int i = 0; i < 64; i++) put(out, row, i, -1);
  int q = 0;
  for (float x = 0.f; x < lim; x += 0.5f) { put(out, 0, q, q * n); q++; }
  int r = 0;
  for (float x = 0.f; x < lim; x += step) { put(out, 1, r, r * n); r++; }
  put(out, 2, 0, q); put(out, 2, 1, r);
}
