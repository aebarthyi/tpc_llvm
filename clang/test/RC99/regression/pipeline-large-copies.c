// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck --check-prefix=COPIES --allow-empty %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-large-ii=128 %s -o /dev/null 2>&1 | FileCheck %s

// A ray against three spheres per pixel (tpc/bench misc/raytrace_spheres_f32):
// interval 109 with 4 stages, but its values live across 5 intervals, so
// the expander makes 5 copies of the kernel. Above an interval of 64
// (-tpc-msched-large-ii) a loop with more copies than stages is left as it
// is (TPCPipelinerLoopInfo::shouldUseSchedule): its copies hold more vector
// registers than there are, and the spills and moves made it 1152 bundles
// for 5 iterations against 217 for one as it is (kernel 588012 cycles
// against 444912).

#define FAR 1.0e30f

#define SPHERE(cx, cy, cz, r)                                                  \
  {                                                                            \
    const float64 b = cx * dx + cy * dy + cz * dz;                            \
    const float64 disc = b * b - (cx * cx + cy * cy + cz * cz - r * r);       \
    float64 t = b - v_sqrt_f32(v_f32_max_b(disc, 0.0f));                      \
    t = v_f32_sel_grt_f32_b(disc, 0.0f, t, FAR);                               \
    t = v_f32_sel_grt_f32_b(t, 0.0f, t, FAR);                                  \
    hx = v_f32_sel_less_f32_b(t, tmin, cx, hx);                                \
    hy = v_f32_sel_less_f32_b(t, tmin, cy, hy);                                \
    hz = v_f32_sel_less_f32_b(t, tmin, cz, hz);                                \
    hinv = v_f32_sel_less_f32_b(t, tmin, 1.0f / r, hinv);                      \
    tmin = v_f32_min_b(t, tmin);                                               \
  }

void main(tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const float64 lane = convert_int64_to_float64((int64)read_lane_id_4b_b(), SW_RHNE);
  int5 c = 0;
  for (int x = start[0] * 64; x < end[0] * 64; x += 64) {
    c[0] = x;
    const float64 u = (lane + (float)x - 256.0f) * (1.0f / 256.0f);
    for (int y = start[1] * 32; y < end[1] * 32; y++) {
      c[1] = y;
      const float v = (128.0f - (float)y) * (1.0f / 256.0f);
      const float64 norm = v_rsqrt_f32(u * u + v * v + 1.0f);
      const float64 dx = u * norm, dy = v * norm, dz = -norm;
      float64 tmin = FAR, hx = 0.0f, hy = 0.0f, hz = 0.0f, hinv = 0.0f;
      SPHERE(0.0f, 0.0f, -3.0f, 1.0f)
      SPHERE(1.5f, 0.5f, -4.0f, 0.7f)
      SPHERE(-1.5f, -0.3f, -3.5f, 0.6f)
      const float64 nx = (tmin * dx - hx) * hinv;
      const float64 ny = (tmin * dy - hy) * hinv;
      const float64 nz = (tmin * dz - hz) * hinv;
      const float64 lambert = v_f32_max_b(nx * 0.57735f + ny * 0.57735f + nz * 0.57735f, 0.0f);
      const float64 sky = 0.2f + 0.3f * dy;
      v_f32_st_tnsr(c, out, v_f32_sel_less_f32_b(tmin, FAR, 0.1f + 0.9f * lambert, sky));
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// COPIES-NOT: Pipelined
