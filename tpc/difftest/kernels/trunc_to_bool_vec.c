// (b & 1) * 5 on a uint64 (and an int64): instcombine makes it a select on the
// truncation of b to <64 x i1>, which the fork could not select ("Cannot select:
// v64i1 = truncate"). Habana's compiler builds it.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64
// DIFFTEST: in  i32 64
// DIFFTEST: out u32 64
// DIFFTEST: out i32 64

void main(tensor in_u, tensor in_s, tensor out_u, tensor out_s) {
  int5 c = 0;
  uint64 b = v_u32_ld_tnsr_b(c, in_u);
  v_u32_st_tnsr(c, out_u, (b & 1U) * 5U);
  int64 s = v_i32_ld_tnsr_b(c, in_s);
  v_i32_st_tnsr(c, out_s, (s & 1) * -3);
}
