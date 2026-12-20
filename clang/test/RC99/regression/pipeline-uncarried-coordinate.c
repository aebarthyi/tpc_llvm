// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -pipeliner-iterative-budget=0 %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -pipeliner-iterative-budget=0 -mllvm -tpc-msched-uncarry-coordinates=false %s -o /dev/null 2>&1 | FileCheck --check-prefix=CARRIED %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -Rpass-analysis=pipeliner -mllvm -tpc-msched-uncarry-coordinates=false %s -o /dev/null 2>&1 | FileCheck %s

// The row loop reuses one int5 for its load and four stores, so the int5 is
// a phi carried from one iteration to the next, although each iteration
// writes dimensions 0 and 1 before it reads them. With the phi, the
// MachinePipeliner's swing order finds no schedule up to 10 cycles above the
// lower bound (31, the vector slot). Scheduled again with each iteration's chain of
// set_indx starting from the int5 the loop starts with, it finds one at 31
// (TPCModuloScheduling.cpp, uncarryCoordinates). The body decodes e4m3fn
// codes, as tpc-mx.h does; difftest uncarried_coordinate_rows.c runs it. The
// iterative search (-pipeliner-iterative-budget) finds one at 31 either way.

void main(tensor codes, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int x = start[0] * 256; x < end[0] * 256; x += 256) {
    for (int y = start[1] * 32; y < end[1] * 32; y++) {
      c[1] = y;
      c[0] = x;
      const uchar256 v = v_u8_ld_tnsr_b(c, codes);
      const uchar256 top = (v & 0x7f) - 0x78;
      const minifloat256 value =
          (minifloat256)v_u8_sel_less_u8_b(top, 7, v & 0xf7, v);
      const minifloat256 flag =
          (minifloat256)v_u8_sel_less_u8_b(top, 7, (uchar256)0x38, (uchar256)0);
      float256 r = convert_minifloat256_to_float256(value, SW_LINEAR);
      const float256 f = convert_minifloat256_to_float256(flag, SW_LINEAR);
      r.v1 = as_float64(as_uint64(r.v1) + (as_uint64(f.v1) & 0x00800000));
      r.v2 = as_float64(as_uint64(r.v2) + (as_uint64(f.v2) & 0x00800000));
      r.v3 = as_float64(as_uint64(r.v3) + (as_uint64(f.v3) & 0x00800000));
      r.v4 = as_float64(as_uint64(r.v4) + (as_uint64(f.v4) & 0x00800000));
      v_f32_st_tnsr(c, out, r.v1);
      c[0] = x + 64;
      v_f32_st_tnsr(c, out, r.v2);
      c[0] = x + 128;
      v_f32_st_tnsr(c, out, r.v3);
      c[0] = x + 192;
      v_f32_st_tnsr(c, out, r.v4);
    }
  }
}

// CHECK: remark: Schedule found with Initiation Interval: 31,
// CHECK: remark: Pipelined succesfully!
// CARRIED: remark: Unable to find schedule
// CARRIED-NOT: Pipelined
