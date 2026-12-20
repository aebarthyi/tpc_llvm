// RUN: %codegen -S -O2 -triple tpc-none-none -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s
// RUN: %codegen -S -O2 -triple tpc-none-none -std=rc99 -target-cpu gaudi2 -mllvm -tpc-msched-predicate-checks=0 %s -o - | FileCheck --check-prefix=JUMP %s

// The tiles of a row are pipelined, and the loop for the iterations that are
// left starts with the same guard: it compares the bounds as registers of
// indices, not the counter, which is their difference. The loop over the rows
// does not change it, so it becomes the predicate of the check for enough
// iterations and of the LOOP, and a row with a few tiles costs no jump for it.

void main(tensor in, tensor out) {
  const int5 begin = get_index_space_offset();
  const int5 end = begin + get_index_space_size();
  for (int row = begin[1]; row < end[1]; ++row) {
    const bfloat128 scale = (bf16)row;
    for (int tile = begin[0]; tile < end[0]; ++tile) {
      const int5 at = {tile * 128, row};
      bfloat128 x = v_bf16_ld_tnsr_b(at, in) * scale;
      x = (x - v_bf16_max_b(x, (bf16)0.25f) * (bf16)0.5f) * (bf16)3.0f;
      v_bf16_st_tnsr(at, out, v_bf16_min_b(x, scale) + x * (bf16)0.125f);
    }
  }
}

// CHECK-LABEL: main:
// CHECK-DAG: cmp_grt.i32 b00001 [[GUARD:%SP[0-9]+]], %I{{[0-9]+}}, %I0
// CHECK-DAG: cmp_grt.i32 [[ENOUGH:%SP[0-9]+]], [[TILES:%S[0-9]+]], {{0x[0-9a-f]+}}, [[GUARD]]
// The rows.
// CHECK: loop %S{{[0-9]+}}, %S{{[0-9]+}}, 1, <, .LBB
// CHECK-NOT: jmpr
// CHECK: jmpr [[REST:.LBB[0-9_]+]], ![[ENOUGH]]
// The kernel.
// CHECK: loop %S{{[0-9]+}}, {{.*}}>, .LBB
// CHECK: [[REST]]:
// CHECK: loop %S{{[0-9]+}}, 0, -1, >, .LBB{{[0-9_]+}}, [[GUARD]]
// The NOP in the delay slot of the LOOP is the only one it waits for.
// CHECK-NEXT: nop
// CHECK-NEXT: .LBB
// CHECK-NOT: {{nop|NOP}}
// CHECK: set_indx

// JUMP-LABEL: main:
// JUMP: cmp_grt.i32 b00001 [[GUARD:%SP[0-9]+]], %I{{[0-9]+}}, %I0
// JUMP: loop %S{{[0-9]+}}, %S{{[0-9]+}}, 1, <, .LBB
// JUMP: jmpr .LBB{{[0-9_]+}}, ![[GUARD]]
// JUMP: jmpr .LBB
