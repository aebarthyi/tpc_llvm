// A row loop that reuses one int5 for its load and four stores, writing the
// dimensions it changes before each access. The MachinePipeliner finds no
// schedule while the coordinate is carried from one iteration to the next,
// and pipelines the loop without carrying it (TPCModuloScheduling.cpp,
// uncarryCoordinates): n = 37 rows run the kernel and leave rows to the loop
// kept for the rest. The body decodes e4m3fn codes, as tpc-mx.h does.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 37
// DIFFTEST: out f32 256 37
// DIFFTEST: index-space 1 1
// DIFFTEST: scalar i32 37

void main(tensor codes, tensor out, int n) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = 0;
  for (int x = start[0] * 256; x < end[0] * 256; x += 256) {
    for (int y = 0; y < n; y++) {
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
