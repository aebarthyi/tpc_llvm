// v_*_ld_g_inc_b and v_*_ld_g_inc_vb (GitHub issue #7), which the fork
// lacked: LD_G to a vector register, the address stepped by the size of an
// element or by the SW_INC_* switch.
//  - out_f row 0: elements 0-7 of f loaded one after another, weighted and
//    summed; row 1: element 8 loaded with SW_INC_8 minus the element after
//    the skipped one (10).
//  - out_b rows 0-1: bytes 0 and 1 of b loaded under the vector predicate
//    "byte of b > 128" and its inverse, the other lanes keep b.
//  - out_h row 0: halves 0-3 of h summed; row 1: a load whose predicate is
//    false (the income) followed by one that loads element 0.
//  - out_n: elements 0 and 1 of n, the second under "lane value > 0".
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 range=-4,4
// DIFFTEST: in  u8 256
// DIFFTEST: in  bf16 128 range=-4,4
// DIFFTEST: in  i32 64 range=-5,5
// DIFFTEST: out f32 64 2
// DIFFTEST: out u8 256 2
// DIFFTEST: out bf16 128 2
// DIFFTEST: out i32 64 2
// DIFFTEST: scalar i32 7
// DIFFTEST: index-space 1 1 1

void main(tensor f, tensor b, tensor h, tensor n, tensor out_f, tensor out_b,
          tensor out_h, tensor out_n, int k) {
  int5 c = 0;
  __global void *p = gen_addr(c, f);
  float64 acc = 0;
  for (int i = 0; i < 8; i++)
    acc += v_f32_ld_g_inc_b(&p) * (float)(i + 1);
  v_f32_st_tnsr(c, out_f, acc);
  float64 x = v_f32_ld_g_inc_b(&p, SW_INC_8);
  float64 y = v_f32_ld_g_inc_b(&p);
  c[1] = 1;
  v_f32_st_tnsr(c, out_f, x - y);

  c = 0;
  uchar256 xb = v_u8_ld_tnsr_b(c, b);
  bool256 m = v_u8_cmp_grt_b(xb, 128);
  __global void *q = gen_addr(c, b);
  uchar256 r0 = v_u8_ld_g_inc_vb(&q, 0, xb, m, 0);
  uchar256 r1 = v_u8_ld_g_inc_vb(&q, 0, xb, m, 1);
  v_u8_st_tnsr(c, out_b, r0);
  c[1] = 1;
  v_u8_st_tnsr(c, out_b, r1);

  c = 0;
  __global void *s = gen_addr(c, h);
  bfloat128 hs = 0;
  for (int i = 0; i < 4; i++)
    hs += v_bf16_ld_g_inc_b(&s);
  v_bf16_st_tnsr(c, out_h, hs);
  s = gen_addr(c, h);
  bfloat128 h0 = v_bf16_ld_g_inc_b(&s, 0, hs, k > 9);
  bfloat128 h1 = v_bf16_ld_g_inc_b(&s, 0, hs, k > 3);
  c[1] = 1;
  v_bf16_st_tnsr(c, out_h, h0 - h1);

  c = 0;
  int64 xn = v_i32_ld_tnsr_b(c, n);
  __global void *t = gen_addr(c, n);
  int64 n0 = v_i32_ld_g_inc_b(&t);
  int64 n1 = v_i32_ld_g_inc_vb(&t, 0, xn, v_i32_cmp_grt_b(xn, 0), 0);
  v_i32_st_tnsr(c, out_n, n0);
  c[1] = 1;
  v_i32_st_tnsr(c, out_n, n1);
}
