// gen_shuffle_map_{32,16,8}bit_nolut and
// gnrt_switch_even_and_odd_elements_dg_ptrn_{32,16}bit: lane patterns that
// do not depend on any input. Each row of the output is one 256-byte control
// vector. Only the LUTs Habana's library sets are stored: lut1..lut3 of the
// 32-bit map, lut1..lut4 of the 16-bit map, all five of the 8-bit map.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out u8 256 14

void main(tensor out) {
  int5 c = 0;
  shuffle_mask_results_t m32 = gen_shuffle_map_32bit_nolut();
  c[1] = 0;  v_u8_st_tnsr(c, out, m32.lut1);
  c[1] = 1;  v_u8_st_tnsr(c, out, m32.lut2);
  c[1] = 2;  v_u8_st_tnsr(c, out, m32.lut3);
  shuffle_mask_results_t m16 = gen_shuffle_map_16bit_nolut();
  c[1] = 3;  v_u8_st_tnsr(c, out, m16.lut1);
  c[1] = 4;  v_u8_st_tnsr(c, out, m16.lut2);
  c[1] = 5;  v_u8_st_tnsr(c, out, m16.lut3);
  c[1] = 6;  v_u8_st_tnsr(c, out, m16.lut4);
  shuffle_mask_results_t m8 = gen_shuffle_map_8bit_nolut();
  c[1] = 7;  v_u8_st_tnsr(c, out, m8.lut1);
  c[1] = 8;  v_u8_st_tnsr(c, out, m8.lut2);
  c[1] = 9;  v_u8_st_tnsr(c, out, m8.lut3);
  c[1] = 10; v_u8_st_tnsr(c, out, m8.lut4);
  c[1] = 11; v_u8_st_tnsr(c, out, m8.lut5);
  c[1] = 12; v_u8_st_tnsr(c, out, gnrt_switch_even_and_odd_elements_dg_ptrn_32bit());
  c[1] = 13; v_u8_st_tnsr(c, out, gnrt_switch_even_and_odd_elements_dg_ptrn_16bit());
}
