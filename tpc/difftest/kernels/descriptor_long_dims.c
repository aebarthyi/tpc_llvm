// get/set_long_dim_size and get/set_long_dim_stride (tpc-descriptor.h), with
// long 8 bytes: each long result takes two rows, low word first.
//  - rows 0-59: size and stride of every dim of three of the descriptors the
//    simulator sets up;
//  - rows 60-119: the same of tensor 0 after its five high words are set to
//    each of three patterns (the descriptor of tensor 0 is restored at the
//    end, and tensor 0 is not accessed);
//  - rows 120-227: set_long_dim_size and set_long_dim_stride of six values,
//    some above 32 bits and negative, on dims 0, 2 and 4 after the high word
//    is set to all ones; each followed by the low size, low stride and high
//    word of that dim, read directly.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 3 5 2 7
// DIFFTEST: in  bf16 128 1 9
// DIFFTEST: out i32 64 228
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x00018fff
// DIFFTEST: scalar i32 0x80000abc
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 5
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x89abcdef
// DIFFTEST: scalar i32 0x00000123
// DIFFTEST: scalar i32 0x00000000
// DIFFTEST: scalar i32 0x80000000
// DIFFTEST: scalar i32 0xfffff000
// DIFFTEST: scalar i32 0x00005a5a

#define PUT(v) (c[1] = row++, v_i32_st_tnsr(c, 2, (int)(v)))
#define PUT64(v) (lv = (v), PUT(lv), PUT(lv >> 32))
#define HIGH_ADDR(t, d) ((t) * 0x50U + 0x3cU + (d) * 4U)

void main(tensor t0, tensor t1, tensor out,
          unsigned h0, unsigned h1, unsigned h2,
          long v0, long v1, long v2, long v3, long v4, long v5) {
  int5 c = 0;
  int row = 0;
  long lv;

  for (int t = 0; t < 3; t++)
    for (unsigned d = 0; d < 5; d++) {
      PUT64(get_long_dim_size(t, d));
      PUT64(get_long_dim_stride(t, d));
    }

  unsigned saved_size[5], saved_stride[5], saved_high[5];
  for (unsigned d = 0; d < 5; d++) {
    saved_size[d] = get_dim_size(0, d);
    saved_stride[d] = get_dim_stride(0, d);
    saved_high[d] = s_u32_ld_l(HIGH_ADDR(0, d), SW_MMIO);
  }

  const unsigned h[3] = {h0, h1, h2};
  for (int i = 0; i < 3; i++)
    for (unsigned d = 0; d < 5; d++) {
      s_u32_st_l(HIGH_ADDR(0, d), h[i] + d, SW_MMIO);
      PUT64(get_long_dim_size(0, d));
      PUT64(get_long_dim_stride(0, d));
    }

  const long v[6] = {v0, v1, v2, v3, v4, v5};
  for (int i = 0; i < 6; i++)
    for (unsigned d = 0; d < 5; d += 2) {
      s_u32_st_l(HIGH_ADDR(0, d), 0xffffffffU, SW_MMIO);
      set_long_dim_size(0, d, v[i]);
      PUT(get_dim_size(0, d));
      PUT(get_dim_stride(0, d));
      PUT(s_u32_ld_l(HIGH_ADDR(0, d), SW_MMIO));
      s_u32_st_l(HIGH_ADDR(0, d), 0xffffffffU, SW_MMIO);
      set_long_dim_stride(0, d, v[i] ^ 0x5a00000000L);
      PUT(get_dim_size(0, d));
      PUT(get_dim_stride(0, d));
      PUT(s_u32_ld_l(HIGH_ADDR(0, d), SW_MMIO));
    }

  for (unsigned d = 0; d < 5; d++) {
    set_dim_size(0, d, saved_size[d]);
    set_dim_stride(0, d, saved_stride[d]);
    s_u32_st_l(HIGH_ADDR(0, d), saved_high[d], SW_MMIO);
  }
}
