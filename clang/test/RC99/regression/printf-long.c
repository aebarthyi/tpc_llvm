// RUN: %tpc_clang -march=gaudi2 -O0 -S -emit-llvm %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi3 -O0 -S -emit-llvm %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -c %s -o /dev/null

// printf of a long or unsigned long (printf_l, printf_ul), which the fork
// lacked. As in Habana's compiler: the start marker 0xabababab, the high word,
// the low word, the format string and the end marker.

#pragma tpc_printf(enable)

void main(tensor a, long x, unsigned long y) {
  printf("l %ld\n", x);
  printf("ul %lu\n", y);
}

// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> splat (i32 -1414812757),
// CHECK:      [[HI:%.*]] = lshr i64 %x, 32
// CHECK-NEXT: trunc {{.*}}i64 [[HI]] to i32
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> %printfsplat.splat,
// CHECK:      trunc i64 %x to i32
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> %printfsplat.splat2,
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> splat (i32 1814372460),
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> splat (i32 2660),
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> splat (i32 -1),
// CHECK:      st.tnsr.v64i32({{.*}}, <64 x i32> splat (i32 -1414812757),
// CHECK:      lshr i64 {{%.*}}, 32
