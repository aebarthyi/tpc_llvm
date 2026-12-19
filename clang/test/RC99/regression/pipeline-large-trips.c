// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -DCHAIN %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass-analysis=pipeliner -DCHAIN -mllvm -tpc-msched-max-mii=64 %s -o /dev/null 2>&1 | FileCheck --check-prefix=CAP %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-large-trips=2 %s -o /dev/null 2>&1 | FileCheck --check-prefix=FEW --allow-empty %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-large-trips=2 -mllvm -tpc-msched-large-ii=72 %s -o /dev/null 2>&1 | FileCheck %s

// Loops whose lower bound on the initiation interval is above 64 cycles,
// up to 128 (-tpc-msched-max-mii), are modulo scheduled; above 64 cycles
// (-tpc-msched-large-ii) the pipelined loop must also win at 6 iterations
// (-tpc-msched-large-trips), its prologue and epilogue included, since its
// trip count is not known (TPCPipelinerLoopInfo::shouldUseSchedule).
//
// CHAIN: 32 multiply-adds and a chain of 31 multiplies, interval 94 with 3
// stages against 250 cycles as it is: pipelined, but not with the cap at 64.
// Otherwise: eight rows of five dependent multiply-adds, interval 72 with 2
// stages against 95 as it is. At 6 iterations 504 cycles against 570:
// pipelined. At 2, 216 against 190: left as it is (qsa_select's loop of
// interval 76, run a few times, took 2736 cycles pipelined, 1824 as it is).

#define P(k) const float64 p##k = v * (float)(k) + (float)(k) * 0.125f;
#define M(k) r = r * (float)(k) + 0.5f;
#define ROW(j)                                                                 \
  {                                                                            \
    c[0] = x + 64 * (j);                                                       \
    float64 r = v_f32_ld_tnsr_b(c, a);                                         \
    M(1) M(2) M(3) M(4) M(5)                                                   \
    v_f32_st_tnsr(c, out, r);                                                  \
  }

void main(tensor a, tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int x = start[0] * 512; x < end[0] * 512; x += 512) {
    for (int y = start[1] * 32; y < end[1] * 32; y++) {
      c[1] = y;
#ifdef CHAIN
      c[0] = x;
      const float64 v = v_f32_ld_tnsr_b(c, a);
      P(1) P(2) P(3) P(4) P(5) P(6) P(7) P(8) P(9) P(10) P(11) P(12) P(13) P(14) P(15) P(16)
      P(17) P(18) P(19) P(20) P(21) P(22) P(23) P(24) P(25) P(26) P(27) P(28) P(29) P(30) P(31) P(32)
      const float64 r = p1 * p2 * p3 * p4 * p5 * p6 * p7 * p8 * p9 * p10 * p11 * p12 * p13 * p14 * p15 * p16 *
                        p17 * p18 * p19 * p20 * p21 * p22 * p23 * p24 * p25 * p26 * p27 * p28 * p29 * p30 * p31 * p32;
      v_f32_st_tnsr(c, out, r);
#else
      ROW(0) ROW(1) ROW(2) ROW(3) ROW(4) ROW(5) ROW(6) ROW(7)
#endif
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// CAP: remark: Minimal Initiation Interval too large: 94 > 64.
// CAP-NOT: Pipelined
// FEW-NOT: Pipelined
