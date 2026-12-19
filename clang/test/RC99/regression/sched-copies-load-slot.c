// RUN: %tpc_clang -march=gaudi2 -O2 -S -mllvm -tpc-asm-format=3 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi3 -O2 -S -mllvm -tpc-asm-format=3 %s -o - | FileCheck %s

// A lane reduction shuffles 16 copies of one vector, the shuffle overwriting
// its copy. A copy issues in the VPU or the load slot, the shuffles in the VPU
// only: once the first shuffle can issue, the remaining copies go to the load
// slot beside the shuffles, as in Habana's code. All of them came before the
// first shuffle, seven in the VPU slot. The shuffles are predicated on a
// kernel argument: one that writes every lane does not read its income, and
// then there is no copy to place (TPCTTIImpl::instCombineIntrinsic).

#define WR_ALL MkWrA(0b11, 0b11, 0b11, 0b11)
#define IDX(e) ((uchar256)(unsigned char)(0x80 | (((e) >> 3) << 5) | ((e) & 7)))

void main(tensor in, tensor out, int on) {
  const bool p = on != 0;
  int5 c = 0;
  float64 x = v_f32_ld_tnsr_b(c, in);
  x = v_f32_min_b(x, v_f32_mov_dual_group_all_b(x, 0xFFFFFFFF, 1, 0, 3, 2, WR_ALL, x));
  x = v_f32_min_b(x, v_f32_mov_dual_group_all_b(x, 0xFFFFFFFF, 2, 3, 0, 1, WR_ALL, x));
  float64 r0 = v_f32_shuffle_b(x, IDX(0), 0, x, p, 0), r1 = v_f32_shuffle_b(x, IDX(1), 0, x, p, 0);
  float64 r2 = v_f32_shuffle_b(x, IDX(2), 0, x, p, 0), r3 = v_f32_shuffle_b(x, IDX(3), 0, x, p, 0);
#pragma unroll
  for (int e = 4; e < 16; e += 4) {
    r0 = v_f32_min_b(r0, v_f32_shuffle_b(x, IDX(e), 0, x, p, 0));
    r1 = v_f32_min_b(r1, v_f32_shuffle_b(x, IDX(e + 1), 0, x, p, 0));
    r2 = v_f32_min_b(r2, v_f32_shuffle_b(x, IDX(e + 2), 0, x, p, 0));
    r3 = v_f32_min_b(r3, v_f32_shuffle_b(x, IDX(e + 3), 0, x, p, 0));
  }
  v_f32_st_tnsr(c, out, v_f32_min_b(v_f32_min_b(r0, r1), v_f32_min_b(r2, r3)));
}

// The first five shuffles issue beside a copy in the load slot.
// CHECK-COUNT-5: mov V{{[0-9]+}}, V{{[0-9]+}}; nop; shuffle.f32
// CHECK: st_tnsr
