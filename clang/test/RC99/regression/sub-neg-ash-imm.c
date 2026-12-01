// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=1 %s -o - | FileCheck %s --check-prefix=CMINUS
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=2 %s -o - | FileCheck %s --check-prefix=NEG
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=3 %s -o - | FileCheck %s --check-prefix=VSRA
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=4 %s -o - | FileCheck %s --check-prefix=SSRA
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=5 %s -o - | FileCheck %s --check-prefix=VVSRA
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=6 %s -o - | FileCheck %s --check-prefix=SVSRA
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DCASE=7 %s -o - | FileCheck %s --check-prefix=S16SRA
// RUN: %tpc_clang -march=gaudi -O2 -S -DCASE=1 %s -o - | FileCheck %s --check-prefix=CMINUS

// c - x and arithmetic shifts right as Habana's compiler builds them: SUB
// with the NEG switch, which gives -(x - c), for c - x and for the negated
// shift amount, and the negated amount as an immediate or one MOV for a
// constant shift, instead of a MOV of 0 or c and a SUB.

void main(tensor a, tensor o, int s) {
  int5 c = {0, 0, 0, 0, 0};
  int64 x = v_i32_ld_tnsr_b(c, a);
#if CASE == 1
  v_i32_st_tnsr(c, o, 7 - x);
#elif CASE == 2
  v_i16_st_tnsr(c, o, -(short128)x);
#elif CASE == 3
  v_i32_st_tnsr(c, o, x >> 7);
#elif CASE == 4
  v_i32_st_tnsr(c, o, s >> 31);
#elif CASE == 5
  c[1] = 1;
  v_i32_st_tnsr(c, o, x >> v_i32_ld_tnsr_b(c, a));
#elif CASE == 6
  v_i32_st_tnsr(c, o, x >> s);
#elif CASE == 7
  short h = s_i16_ld_l(0);
  v_i16_st_tnsr(c, o, (short)(h >> 3));
#endif
}

// CMINUS-NOT: mov.i32 %V{{[0-9]+}}, 0x7
// CMINUS: sub.i32 neg %V{{[0-9]+}}, %V{{[0-9]+}}, 0x7
// NEG-NOT: mov.i16 %V{{[0-9]+}}, 0x0
// NEG: sub.i16 neg %V{{[0-9]+}}, %V{{[0-9]+}}, 0x0
// VSRA: mov.i32 [[A:%S[0-9]+]], -0x7
// VSRA: ash.i32 %V{{[0-9]+}}, %V{{[0-9]+}}, [[A]]
// SSRA-NOT: sub.i32
// SSRA: ash.i32 %S{{[0-9]+}}, %S{{[0-9]+}}, -0x1f
// VVSRA-NOT: mov.i32 %V{{[0-9]+}}, 0x0
// VVSRA: sub.i32 neg [[N:%V[0-9]+]], %V{{[0-9]+}}, 0x0
// VVSRA: ash.i32 %V{{[0-9]+}}, %V{{[0-9]+}}, [[N]]
// SVSRA: sub.i32 neg [[N:%S[0-9]+]], %S{{[0-9]+}}, 0x0
// SVSRA: ash.i32 %V{{[0-9]+}}, %V{{[0-9]+}}, [[N]]
// S16SRA: mov.i32 [[A:%S[0-9]+]], 0xfffd
// S16SRA: ash.i16 %S{{[0-9]+}}, %S{{[0-9]+}}, [[A]]
