// exp_approximated_4th_order_bf16 on every bf16 bit pattern: row r holds the patterns 128 r to
// 128 r + 127, one per lane.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out bf16 128 512
// DIFFTEST: index-space 512

void main(tensor out) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  const ushort128 lane = read_lane_id_2b_b();
  int5 c = 0;
  for (int r = start[0]; r < end[0]; r++) {
    c[1] = r;
    const ushort128 bits = v_u16_add_b(lane, (unsigned short)(r * 128), 0, 0, 1, 0);
    v_bf16_st_tnsr(c, out, exp_approximated_4th_order_bf16(*(const bfloat128 *)&bits));
  }
}
