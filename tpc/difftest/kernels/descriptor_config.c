// get_tensor_config, set_tensor_config, get_tensor_data_type, get_tensor_dims,
// get_tensor_valid_dims, get_tensor_last_dim, set_tensor_last_dim and
// config_add_one_dim. Each output row holds one value in every lane.
//
// Rows 0-29: the fields of the five descriptors the simulator sets up (8-,
// 16- and 32-bit tensors). Rows 30-101: the twelve configurations passed as
// scalars, written to the descriptor of tensor 0 (which is not accessed) and
// read back. Rows 102-341: 40 random configurations from tensor 3, with a
// data type of 13..15 (which the simulator's gen_addr rejects) made 12. The
// descriptor of tensor 0 is restored before every gen_addr. Rows
// 342-389: set_tensor_last_dim with 0..9, 16 and 0xffff from two starting
// configurations. Rows 390-392: config_add_one_dim of constants.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32  64 3 2
// DIFFTEST: in  bf16 128 5
// DIFFTEST: in  i8   256 1 1 1 2
// DIFFTEST: in  u32  40
// DIFFTEST: out i32  64 400
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x00041f02
// DIFFTEST: scalar i32 0x00000b00
// DIFFTEST: scalar i32 0x00001e00
// DIFFTEST: scalar i32 0x00031701
// DIFFTEST: scalar i32 0x0005130a
// DIFFTEST: scalar i32 0x00061f0f
// DIFFTEST: scalar i32 0x07071100
// DIFFTEST: scalar i32 0xf800c0f0
// DIFFTEST: scalar i32 0x00042f02
// DIFFTEST: scalar i32 0x00040f02

#define PUT(v) (c[1] = row++, v_i32_st_tnsr(c, 4, (int)(v)))

#define FIELDS(t, cfg)                  \
  do {                                  \
    PUT(get_tensor_config(t));          \
    PUT(get_tensor_data_type(t));       \
    PUT(get_tensor_dims(t));            \
    PUT(get_tensor_last_dim(t));        \
    PUT(get_tensor_valid_dims(t));      \
    PUT(config_add_one_dim(cfg));       \
  } while (0)

void main(tensor t0, tensor t1, tensor t2, tensor pats, tensor out,
          unsigned p0, unsigned p1, unsigned p2, unsigned p3, unsigned p4,
          unsigned p5, unsigned p6, unsigned p7, unsigned p8, unsigned p9,
          unsigned p10, unsigned p11) {
  int5 c = 0;
  int row = 0;

  for (int t = 0; t < 5; t++)
    FIELDS(t, get_tensor_config(t));

  const unsigned cfg0 = get_tensor_config(0);
  const unsigned p[12] = {p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11};
  for (int i = 0; i < 12; i++) {
    set_tensor_config(0, p[i]);
    FIELDS(0, p[i]);
  }
  set_tensor_config(0, cfg0);

  for (int i = 0; i < 40; i++) {
    int5 k = {i, 0, 0, 0, 0};
    unsigned v = s_u32_ld_g((__global unsigned *)gen_addr(k, pats));
    if ((v & 0xfU) > 12)
      v &= ~0x3U;
    set_tensor_config(0, v);
    FIELDS(0, v);
    set_tensor_config(0, cfg0);
  }

  for (int s = 0; s < 2; s++) {
    for (unsigned d = 0; d < 12; d++) {
      set_tensor_config(0, s ? p1 : p2);
      set_tensor_last_dim(0, d < 10 ? d : d == 10 ? 16 : 0xffff);
      PUT(get_tensor_config(0));
      PUT(get_tensor_last_dim(0));
    }
  }

  PUT(config_add_one_dim(0));
  PUT(config_add_one_dim(0xffffffffU));
  PUT(config_add_one_dim(0x00041f02U));
}
