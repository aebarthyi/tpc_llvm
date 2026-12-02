// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -mllvm -ignore-mem-overflow 2>&1 | FileCheck %s --check-prefix=IGNORE
// RUN: not %tpc_clang -march=gaudi2 -O2 -S -DTILES=48 -DROWS=319 %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=ERR

// Each row keeps TILES vectors in registers between its two loops, and LICM
// hoists the TILES weight loads out of the row loop: about twice as many
// vectors as the 40 registers, and S leaves only 4 vectors of VLM for the
// spills. Scheduling every block within the registers (the second code
// generation, see vector-spill-retry.c) cannot help, since the weights live
// through every block. The third puts the loop invariant weight loads back
// next to their uses and keeps machine LICM from hoisting them again, so
// each weight takes a register for one multiply. Habana's compiler fails on
// this kernel with "Too many vector spills" (deepseek_v41_input_norm_bf16 is
// the same shape in a corpus kernel that it builds).
//
// -ignore-mem-overflow keeps the first output, with a warning per spill
// that does not fit. When even the third attempt does not fit (48 vectors
// per row, no VLM left), it reports the error, once.

#ifndef TILES
#define TILES 36
#endif
#ifndef ROWS
#define ROWS 316
#endif
__local__ float64 S[ROWS];

void main(tensor in, tensor w, tensor out, int rows) {
  for (int r = 0; r < rows; r++) {
    float64 x[TILES];
    float64 sum = 0;
#pragma unroll
    for (int t = 0; t < TILES; t++) {
      x[t] = v_f32_ld_tnsr_b((int5){t * 64, r}, in);
      sum += x[t] * x[t];
    }
    float64 s = sum * S[r & 3];
#pragma unroll
    for (int t = 0; t < TILES; t++)
      v_f32_st_tnsr((int5){t * 64, r}, out,
                    x[t] * s * v_f32_ld_tnsr_b((int5){t * 64, 0}, w));
  }
}

// CHECK-LABEL: main:
// CHECK-NOT:   ld_tnsr
// CHECK:       loop
// CHECK:       ld_tnsr
// CHECK:       halt

// IGNORE:      Warning: Too many vector spills
// IGNORE-LABEL: main:
// IGNORE:      ld_tnsr
// IGNORE:      loop

// ERR:     error in backend: Too many vector spills
// ERR-NOT: Too many vector spills
