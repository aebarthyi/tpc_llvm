// A bool256 chosen by a scalar condition, r = n ? a : b, for n = 0 and
// n = 3 at run time: a predicated MOV of the predicate register. The fork
// could not select it before. Each row is the input plus 1 where r holds.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64
// DIFFTEST: out i32 64 2
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 3

void main(tensor in, tensor out, int n0, int n1) {
  int5 c = 0;
  const int64 v = v_i32_ld_tnsr_b(c, in, 0, 0, 1, 0);
  const bool256 a = from_bool64(v_i32_cmp_grt_b(v, 0, 0, to_bool64((bool256){0}), 1, 0));
  const bool256 b = from_bool64(v_i32_cmp_less_b(v, 1 << 30, 0, to_bool64((bool256){0}), 1, 0));
  const bool256 r0 = n0 ? a : b;
  const bool256 r1 = n1 ? a : b;
  v_i32_st_tnsr(c, out, v_i32_add_vb(v, 1, 0, v, to_bool64(r0), 0), 0, 1, 0);
  c[1] = 1;
  v_i32_st_tnsr(c, out, v_i32_add_vb(v, 1, 0, v, to_bool64(r1), 0), 0, 1, 0);
}
