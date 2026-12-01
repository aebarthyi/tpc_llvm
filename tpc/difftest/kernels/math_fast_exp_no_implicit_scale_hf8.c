// fast_exp_no_implicit_scale_hf8 on every f8_143 bit pattern, one per lane.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out u8 256
// DIFFTEST: index-space 1

void main(tensor out) {
  int5 c = 0;
  const uchar256 bits = read_lane_id_1b_b();
  const minifloat256 r = fast_exp_no_implicit_scale_hf8(*(const minifloat256 *)&bits);
  v_u8_st_tnsr(c, out, *(const uchar256 *)&r);
}
