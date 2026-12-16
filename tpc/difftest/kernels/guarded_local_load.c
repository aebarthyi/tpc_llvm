// Loads from local memory that a condition guards, as a tree walk's
// PAR[r] under r > 0: the index is in the array whenever the condition holds,
// and outside it (negative) otherwise. When the branch around such a load is
// replaced by predicates, the load must be predicated too: done unconditionally
// it read outside local memory, and the simulator stopped ("Wrong SLM
// address"); a vector one past 16 KB resets the card when the kernel has
// lookups.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 96 range=-40,31
// DIFFTEST: in  i32 64 range=-40,15
// DIFFTEST: in  f32 1024
// DIFFTEST: out i32 64
// DIFFTEST: out f32 64 64

__local__ int PAR[32];
__local__ float64 ROW[16];

void main(tensor ins, tensor inr, tensor inv, tensor outs, tensor outv) {
  for (int t = 0; t < 32; ++t) {
    int5 c = {t, 0, 0, 0, 0};
    PAR[t] = s_i32_ld_g(gen_addr(c, ins)) & 31;
  }
  for (int t = 0; t < 16; ++t) {
    int5 c = {t * 64, 0, 0, 0, 0};
    ROW[t] = v_f32_ld_tnsr_b(c, inv);
  }
  float64 acc = 1.0f;
  for (int u = 0; u < 64; ++u) {
    int5 c = {32 + u, 0, 0, 0, 0};
    const int r = s_i32_ld_g(gen_addr(c, ins));
    const int p = r > 0 ? PAR[r] : r - 1;
    const int q = p > 0 ? PAR[p] : p - 1;
    int5 o = {u, 0, 0, 0, 0};
    s_i32_st_g(gen_addr(o, outs), q);

    int5 cr = {u, 0, 0, 0, 0};
    const int i = s_i32_ld_g(gen_addr(cr, inr));
    acc = i >= 0 ? ROW[i] * acc + 0.5f : acc * 0.75f;
    int5 v = {0, u, 0, 0, 0};
    v_f32_st_tnsr(v, outv, acc);
  }
}
