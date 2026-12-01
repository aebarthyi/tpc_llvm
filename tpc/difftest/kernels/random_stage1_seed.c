// gen_stage1_seed_v64f32 for ten scalar seeds: 0 (taken as 1), 1, -1,
// INT_MIN, INT_MAX, 63, 64, 2^24 + 1 (int -> float rounds), -72496 (the
// scalar term seed + (seed & 63) * 4531 is 0, so its reciprocal is of 0) and
// 0x9E3779B9. Each seed's 64 lanes go to one row.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out f32 64 10
// DIFFTEST: index-space 1
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar i32 -1
// DIFFTEST: scalar i32 -2147483648
// DIFFTEST: scalar i32 2147483647
// DIFFTEST: scalar i32 63
// DIFFTEST: scalar i32 64
// DIFFTEST: scalar i32 16777217
// DIFFTEST: scalar i32 -72496
// DIFFTEST: scalar u32 0x9E3779B9

void main(tensor out, int s0, int s1, int s2, int s3, int s4, int s5, int s6,
          int s7, int s8, int s9) {
  int5 c = {0, 0, 0, 0, 0};
  c[1] = 0; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s0));
  c[1] = 1; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s1));
  c[1] = 2; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s2));
  c[1] = 3; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s3));
  c[1] = 4; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s4));
  c[1] = 5; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s5));
  c[1] = 6; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s6));
  c[1] = 7; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s7));
  c[1] = 8; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s8));
  c[1] = 9; v_f32_st_tnsr(c, out, gen_stage1_seed_v64f32(s9));
}
