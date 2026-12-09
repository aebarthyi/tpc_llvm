// A helper function that is neither static nor inlined (GitHub issue #7): the
// fork stopped with "Function 'add1' is used but not defined", since RC99
// makes every function inline and C gives an inline function with external
// linkage no body; noinline kept it from being inlined. Habana's compiler
// inlines it, as the fork now does.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 4
// DIFFTEST: out f32 64 4
// DIFFTEST: scalar i32 2
// DIFFTEST: index-space 1 1 1

__attribute__((noinline)) int add1(int v) { return v + 1; }
__attribute__((noinline)) float64 twice(float64 x) { return x + x; }

void main(tensor in, tensor out, int k) {
  int5 c = 0;
  for (int r = 0; r < 4; r++) {
    c[1] = r;
    float64 x = v_f32_ld_tnsr_b(c, in);
    c[1] = add1(r + k) % 4;
    v_f32_st_tnsr(c, out, twice(x));
  }
}
