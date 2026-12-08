// bool in scalar local memory: an array with run-time indices, its copy, fill
// and shift, structs with bool members, a bool global and bit-fields. bool is 4
// bytes, so that no store touches a neighbour.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  i32 32 4
// DIFFTEST: out i32 32 4 8
// DIFFTEST: index-space 1 4
// DIFFTEST: scalar i32 5
// DIFFTEST: scalar i32 11

struct Mark {
  bool odd;
  int value;
  bool big;
};
struct Flags {
  bool a : 1;
  bool b : 1;
};
bool any;

void main(tensor in, tensor out, int k, int m) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
#define PUT(N, V)                                                              \
  o[0] = j;                                                                    \
  o[2] = N;                                                                    \
  s_i32_st_g(gen_addr(o, out), V);
  for (int y = start[1]; y < end[1]; y++) {
    bool x[32], z[32];
    struct Mark marks[32];
    struct Flags f[32];
    int5 c = {0, y, 0, 0, 0}, o = {0, y, 0, 0, 0};
    any = 0;
    for (int j = 0; j < 32; j++) {
      c[0] = j;
      int v = s_i32_ld_g(gen_addr(c, in));
      x[j] = v & 4;
      z[j] = v > 0;
      marks[j].odd = v & 1;
      marks[j].value = v;
      marks[j].big = v > 100 || v < -100;
      f[j].a = v & 8;
      f[j].b = v & 16;
      any |= x[j] && z[j];
    }
    for (int j = 0; j < 32; j++) { PUT(0, x[(j * k) & 31]) }
    for (int j = 0; j < 32; j++) {
      PUT(1, marks[(j + m) & 31].odd + 2 * marks[(j * k) & 31].big +
                 (marks[j].value & 1) * 4)
    }
    for (int j = 0; j < 32; j++) { PUT(2, f[(j + k) & 31].a * 2 + f[(j * m) & 31].b + any * 4) }
    for (int j = 0; j < m; j++) x[j] = z[j];
    for (int j = 0; j < 32; j++) { PUT(3, x[(j + k) & 31]) }
    for (int j = 0; j < 7; j++) z[j] = 0;
    for (int j = 20; j < 20 + k; j++) z[j] = 1;
    for (int j = 0; j < 32; j++) { PUT(4, z[(j * k) & 31]) }
    x[k] = !x[k];
    x[m] = !x[m];
    for (int j = 0; j < 32; j++) { PUT(5, x[(j + m) & 31] ? 10 : 20) }
    for (int j = 0; j < 16; j++) x[j] = z[j + 8];
    x[k] ^= x[m];
    for (int j = 0; j < 32; j++) { PUT(6, x[(j * m) & 31]) }
    for (int j = 0; j < 32; j++) { PUT(7, sizeof(bool) + sizeof(x) + sizeof(struct Mark)) }
  }
}
