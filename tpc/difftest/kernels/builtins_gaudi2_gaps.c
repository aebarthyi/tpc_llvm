// gaudi2 builtins the fork could not compile: i_i32_cmp_* ("cannot compile
// this builtin function yet"; the header also lacked its switches), v_i1_ld_g,
// v_bf16_ld_g_vb and v_f16_ld_g_vb (no case), s_i1_st_g_inc (a bool has no
// whole byte: "Invalid item size"), s_f8_ld_g_inc and s_f8_st_g_inc (minifloat
// pointer type string "q*3*" asserted) and s_f16_xor (a bf16 income).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 8 range=-3,3
// DIFFTEST: in  u8 256
// DIFFTEST: in  bf16 128
// DIFFTEST: in  f16 128
// DIFFTEST: in  f8_143 8
// DIFFTEST: out i32 16 1 1
// DIFFTEST: out u8 256 2 1
// DIFFTEST: out bf16 128 1 1
// DIFFTEST: out f16 128 2 1
// DIFFTEST: out f8_143 8
// DIFFTEST: index-space 1 1 1
void main(tensor ints, tensor bytes, tensor bfs, tensor hs, tensor f8s,
          tensor out_i, tensor out_b, tensor out_bf, tensor out_h, tensor out_f8) {
  int5 c = 0;

  // Columns 0-11 of out_i: int5 comparisons with all dimensions and with dim 0.
  int v[8];
  for (int i = 0; i < 8; i++) {
    c[0] = i;
    v[i] = s_i32_ld_g(gen_addr(c, ints));
  }
  int5 a = {v[0], v[1], v[2], v[3], v[4]};
  int5 b = {v[3], v[4], v[5], v[6], v[7]};
  int r[12];
  r[0] = i_i32_cmp_eq(a, b, 0b11111);
  r[1] = i_i32_cmp_neq(a, b, 0b11111);
  r[2] = i_i32_cmp_less(a, b, 0b11111);
  r[3] = i_i32_cmp_leq(a, b, 0b11111);
  r[4] = i_i32_cmp_grt(a, b, 0b11111);
  r[5] = i_i32_cmp_geq(a, b, 0b11111);
  r[6] = i_i32_cmp_eq(a, b, 0b00001);
  r[7] = i_i32_cmp_neq(a, b, 0b00001);
  r[8] = i_i32_cmp_less(a, b, 0b00001);
  r[9] = i_i32_cmp_leq(a, b, 0b00001);
  r[10] = i_i32_cmp_grt(a, b, 0b00001);
  r[11] = i_i32_cmp_geq(a, b, 0b00001);
  c = 0;
  for (int i = 0; i < 12; i++) {
    c[0] = i;
    s_i32_st_g(gen_addr(c, out_i), r[i]);
  }

  // Row 0 of out_b: a byte vector plus 1 where a bit loaded by v_i1_ld_g is set.
  // Row 1: bools stored by s_i1_st_g_inc.
  c = 0;
  uchar256 x = v_u8_ld_tnsr_b(c, bytes);
  bool256 m = v_i1_ld_g(gen_addr(c, bytes));
  v_u8_st_tnsr(c, out_b, v_u8_add_vb(x, 1, 0, x, m, 0));
  c[1] = 1;
  __global bool *pb = (__global bool *)gen_addr(c, out_b);
  s_i1_st_g_inc(&pb, v[0] > v[3]);
  s_i1_st_g_inc(&pb, v[1] > v[4]);
  s_i1_st_g_inc(&pb, v[2] > v[5]);
  s_i1_st_g_inc(&pb, v[3] > v[6]);

  // Predicated vector global loads: the lanes greater than zero load.
  c = 0;
  bfloat128 xb = v_bf16_ld_tnsr_b(c, bfs);
  bfloat128 yb = v_bf16_ld_g_vb(gen_addr(c, bfs), 0, -xb, v_bf16_cmp_grt_b(xb, 0), 0);
  v_bf16_st_tnsr(c, out_bf, yb);
  half128 xh = v_f16_ld_tnsr_b(c, hs);
  half128 yh = v_f16_ld_g_vb(gen_addr(c, hs), 0, -xh, v_f16_cmp_grt_b(xh, 0), 0);
  v_f16_st_tnsr(c, out_h, yh);

  // Row 1 of out_h, element 0: an f16 xor.
  c[0] = 0;
  half h0 = s_f16_ld_g(gen_addr(c, hs));
  c[0] = 1;
  half h1 = s_f16_ld_g(gen_addr(c, hs));
  c[0] = 0;
  c[1] = 1;
  s_f16_st_g(gen_addr(c, out_h), s_f16_xor(h0, h1));

  // out_f8: the first four f8 bytes copied in reverse order through stepping
  // pointers.
  c = 0;
  __global minifloat *src = (__global minifloat *)gen_addr(c, f8s);
  minifloat f0 = s_f8_ld_g_inc(&src);
  minifloat f1 = s_f8_ld_g_inc(&src);
  minifloat f2 = s_f8_ld_g_inc(&src);
  minifloat f3 = s_f8_ld_g_inc(&src);
  __global minifloat *dst = (__global minifloat *)gen_addr(c, out_f8);
  s_f8_st_g_inc(&dst, f3);
  s_f8_st_g_inc(&dst, f2);
  s_f8_st_g_inc(&dst, f1);
  s_f8_st_g_inc(&dst, f0);
}
