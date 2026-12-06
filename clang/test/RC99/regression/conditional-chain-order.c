// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DSAME %s -o - | FileCheck %s --check-prefix=SAME

// Two instructions writing one register under one predicate with opposite
// polarities, the second taking the first's result as income, make up a
// conditional chain: only one of them writes each lane, so the second need
// not wait for the first. Whether the second follows the first used to be
// read off the order of the predicate's use list, which is not the order of
// the instructions: math_log_bf16 compiled to different code from run to
// run. The instructions are now scanned in order, past the headers of the
// bundles, which repeat the add's kill of the predicate. With the same
// polarity (-DSAME) the add waits for the mul's result.

#ifdef SAME
#define POL 1
#else
#define POL 0
#endif

void main(tensor in, tensor out) {
  int5 c = 0;
  const float64 x = v_f32_ld_tnsr_b(c, in);
  c[0] = 64;
  const float64 y = v_f32_ld_tnsr_b(c, in);
  const bool64 p = v_f32_cmp_grt_b(x, 0.0f, 0, (bool64){0}, 1, 0);
  float64 r = x;
  r = v_f32_mul_vb(r, y, 0, r, p, 1);
  r = v_f32_add_vb(r, y, 0, r, p, POL);
  c[0] = 0;
  v_f32_st_tnsr(c, out, r);
}

// CHECK:      mul.f32 {{.*}}, !%VP1
// CHECK-NEXT: NOP
// CHECK-NEXT: add.f32 {{.*}}, %VP1

// SAME:      mul.f32 {{.*}}, !%VP1
// SAME-NEXT: NOP
// SAME-NEXT: NOP
// SAME-NEXT: NOP
// SAME-NEXT: NOP
// SAME-NEXT: NOP
// SAME-NEXT: add.f32 {{.*}}, !%VP1
