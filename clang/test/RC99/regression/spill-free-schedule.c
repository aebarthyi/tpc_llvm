// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=14 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=14 -mllvm -tpc-sched-tight=false %s -o - | FileCheck --check-prefix=OFF %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=18 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=18 -mllvm -tpc-sched-tight=false %s -o - | FileCheck --check-prefix=OFF %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=26 %s -o %t.on.s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DROWS=26 -mllvm -tpc-sched-tight=false %s -o %t.off.s
// RUN: FileCheck --check-prefix=OFF %s < %t.on.s
// RUN: sed '/tpc_compiler/,$d' %t.on.s > %t.on.code
// RUN: sed '/tpc_compiler/,$d' %t.off.s > %t.off.code
// RUN: diff %t.on.code %t.off.code

// The copies of the unrolled loop overlap so far that the block needs a few
// more vector registers than there are, with the index vectors live through it,
// and the allocator spilled those, to load them in every iteration. Another
// schedule is as short and fits: with 14 rows one that leaves 4 registers free,
// with 18 one that leaves 1. With 26 rows both are longer (up to 24 rows one
// with at most one spill is found). The first schedule is then kept, and the
// allocator spills as if the others had not been tried: the instructions moved
// for them left their slot indexes behind, which changed the spill weights.

void main(tensor in, tensor index, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  uchar256 pick[ROWS];
  int5 p = {0, 0, 0, 0, 0};
#pragma unroll
  for (int j = 0; j < ROWS; j++) {
    p[1] = j;
    pick[j] = v_u8_ld_tnsr_b(p, index);
  }
  int5 c = {0, 0, 1, 0, 0};
  const float64 d0 = v_f32_ld_tnsr_b(c, in);
  c[0] = 64;
  const float64 d1 = v_f32_ld_tnsr_b(c, in);
  for (int g = start[1]; g < end[1]; g++) {
    int5 kc = {0, g, 2, 0, 0};
    const float64 k = v_f32_ld_tnsr_b(kc, in);
    kc[0] = 64;
    const float64 e = v_f32_ld_tnsr_b(kc, in);
#pragma unroll
    for (int j = 0; j < ROWS; j++) {
      const float64 kj = v_f32_shuffle_b(k, pick[j], 0, k);
      const float64 ej = v_f32_shuffle_b(e, pick[j], 0, e);
      int5 x = {0, g * ROWS + j, 0, 0, 0};
      const float64 x0 = v_f32_ld_tnsr_b(x, in);
      v_f32_st_tnsr(x, out, v_f32_mac_b(kj, d0, x0 * ej));
      x[0] = 64;
      const float64 x1 = v_f32_ld_tnsr_b(x, in);
      v_f32_st_tnsr(x, out, v_f32_mac_b(kj, d1, x1 * ej));
    }
  }
}

// CHECK:     Loop Header
// CHECK-NOT: ld_l_v
// CHECK:     halt

// OFF:       Loop Header
// OFF:       ld_l_v
// OFF:       halt
