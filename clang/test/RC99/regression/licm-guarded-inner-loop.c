// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - | FileCheck %s

// Machine LICM does not move a cheap invariant that may not execute in the
// loop, and remembered that answer for a block from the loop it asked about
// first, the outermost. An inner loop's header behind the loop's guard is not
// executed in every iteration of the outer loop, so nothing cheap left the
// inner loop either: here V_LANE_ID_8, and with it the control of the SHUFFLE
// that widens x, computed again for each vector
// (deepseek_v41_dense_source_fp8_decode: 1.13 times the cycles).

void main(tensor in, tensor key, tensor out) {
  const int5 b = get_index_space_offset(), e = b + get_index_space_size();
  int5 c = {0};
  for (int y = b[1]; y < e[1]; y++) {
    for (int i = b[0]; i < e[0]; i++) {
      c[0] = i * 256;
      c[1] = y * y;
      const uchar256 x = v_u8_shuffle_b(v_u8_ld_tnsr_b(c, in), v_u8_ld_tnsr_b(c, key), 0, 0);
      v_u32_st_tnsr(c, out, convert_uchar256_to_uint256(x, SW_LINEAR).v2);
    }
  }
}

// CHECK:     This Loop Header: Depth=1
// CHECK:     shr.i8 [[LANE:%V[0-9]+]], %V_LANE_ID_8, 0x2
// CHECK:     This Inner Loop Header: Depth=2
// CHECK-NOT: V_LANE_ID_8
// CHECK:     halt
