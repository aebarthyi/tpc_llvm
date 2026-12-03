// RUN: %clang_cc1 -triple=tpc -emit-llvm -std=rc99 -target-cpu gaudi2 -verify %s -o /dev/null

// The switches of an instruction, and a few other operands, are immediate
// fields of it. The fork asserted on a variable one (release builds read an
// uninitialized value, as Habana's compiler does: its ld_tnsr got random
// switches, unpack and direct) or failed in the backend with "Cannot
// select"; each is now an error at the argument. An argument the compiler
// can fold, such as a const local, is accepted as before.

void main(tensor in, tensor out, int sw, unsigned b, int x) {
  int5 c = 0;
  __global float *p = (__global float *)gen_addr(c, in);
  float64 a = v_f32_ld_tnsr_b(c, in);
  const int folded = SW_SAT;

  float s = s_f32_ld_g_inc(&p, sw, 0.0f, 1, 0);             // expected-error {{argument to 's_f32_ld_g_inc' must be a constant integer}}
  float64 t = v_f32_ld_tnsr_b(c, in, sw, a, 1, 0);          // expected-error {{argument to 'v_f32_ld_tnsr_b' must be a constant integer}}
  int d = s_i32_sub(x, 3, sw, 0, 1, 0);                     // expected-error {{argument to 's_i32_sub' must be a constant integer}}
  int64 v = v_convert_f32_to_i32_b(a, sw, 0, 1, 0);         // expected-error {{argument to 'v_convert_f32_to_i32_b' must be a constant integer}}
  float64 u = v_f32_shuffle_b(a, (uchar256)0, sw, a, 1, 0); // expected-error {{argument to 'v_f32_shuffle_b' must be a constant integer}}
  float64 g = v_f32_mov_group_b(a, b, 5, a, 1, 0);          // expected-error {{argument to 'v_f32_mov_group_b' must be a constant integer}}
  s_f32_st_g(p, s, sw, 1, 0);                               // expected-error {{argument to 's_f32_st_g' must be a constant integer}}
  aso(sw, 1, 0);                                            // expected-error {{argument to 'aso' must be a constant integer}}

  int e = s_i32_sub(x, 3, folded, 0, 1, 0);
  v_f32_st_tnsr(c, out, t + u + g + (float64)v + s + d + e);
}
