// A vector comparison whose first operand is a scalar: the instruction takes
// the scalar second, and the fork swapped the operands without swapping the
// comparison (v_f32_cmp_less_b(3.0f, x) was x < 3). Habana's compiler mirrors it.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 range=-6,6
// DIFFTEST: out f32 64 6 1
// DIFFTEST: out i32 64 4 1
// DIFFTEST: index-space 1 1 1
void main(tensor in, tensor out, tensor out_i) {
  int5 c = 0;
  int64 y = v_i32_ld_tnsr_b(c, in);
  float64 x = v_convert_i32_to_f32_b(y);

  int5 o = 0;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_less_b(2.0f, x), 0));
  o[1] = 1;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_leq_b(2.0f, x), 0));
  o[1] = 2;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_grt_b(2.0f, x), 0));
  o[1] = 3;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_geq_b(2.0f, x), 0));
  o[1] = 4;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_eq_b(2.0f, x), 0));
  o[1] = 5;
  v_f32_st_tnsr(o, out, v_f32_add_vb(x, 100.0f, 0, x, v_f32_cmp_neq_b(2.0f, x), 0));

  o[1] = 0;
  v_i32_st_tnsr(o, out_i, v_i32_add_vb(y, 100, 0, y, v_i32_cmp_less_b(-1, y), 0));
  o[1] = 1;
  v_i32_st_tnsr(o, out_i, v_i32_add_vb(y, 100, 0, y, v_i32_cmp_leq_b(-1, y), 0));
  o[1] = 2;
  v_i32_st_tnsr(o, out_i, v_i32_add_vb(y, 100, 0, y, v_i32_cmp_grt_b(-1, y), 0));
  o[1] = 3;
  v_i32_st_tnsr(o, out_i, v_i32_add_vb(y, 100, 0, y, v_i32_cmp_geq_b(-1, y), 0));
}
