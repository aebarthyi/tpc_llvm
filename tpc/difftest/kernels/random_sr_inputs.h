// Inputs of the stochastic-rounding kernels: rows of 256 bf16 bit patterns,
// read from u16 tensors (two 128-element halves per row).

// Row r of tensor t, bits & mask, the sign bit flipped in odd elements.
static inline bfloat256 sr_row(int t, int r, unsigned short mask) {
  int5 c = {0, r, 0, 0, 0};
  const ushort128 sign = (V_LANE_ID_16 & 1) << 15;
  bfloat256 x;
  x.v1 = as_bfloat128((v_u16_ld_tnsr_b(c, t) & mask) ^ sign);
  c[0] = 128;
  x.v2 = as_bfloat128((v_u16_ld_tnsr_b(c, t) & mask) ^ sign);
  return x;
}

#define SR_SPECIAL(v, idx, n, bits) v = v_u16_sel_eq_u16_b(idx, n, bits, v)

// 16 special values: +-0, +-inf, NaNs, bf16 denormals, the largest f8_152
// (57344) and its negative, 2^-14 (smallest normal f8_152), -2^-16 and 2^-15
// (f8_152 denormals), 65536 (just past the f8_152 range) and -bf16 max. The
// second half has them rotated by 8.
static inline ushort128 sr_specials_half(ushort128 idx) {
  ushort128 v = 0;
  SR_SPECIAL(v, idx, 1, 0x8000);
  SR_SPECIAL(v, idx, 2, 0x7F80);
  SR_SPECIAL(v, idx, 3, 0xFF80);
  SR_SPECIAL(v, idx, 4, 0x7FC0);
  SR_SPECIAL(v, idx, 5, 0xFFC1);
  SR_SPECIAL(v, idx, 6, 0x7F81);
  SR_SPECIAL(v, idx, 7, 0x0001);
  SR_SPECIAL(v, idx, 8, 0x807F);
  SR_SPECIAL(v, idx, 9, 0x4760);
  SR_SPECIAL(v, idx, 10, 0xC760);
  SR_SPECIAL(v, idx, 11, 0x3880);
  SR_SPECIAL(v, idx, 12, 0xB780);
  SR_SPECIAL(v, idx, 13, 0x3800);
  SR_SPECIAL(v, idx, 14, 0x4780);
  SR_SPECIAL(v, idx, 15, 0xFF7F);
  return v;
}

static inline bfloat256 sr_specials(void) {
  const ushort128 lane = V_LANE_ID_16;
  bfloat256 x;
  x.v1 = as_bfloat128(sr_specials_half(lane & 15));
  x.v2 = as_bfloat128(sr_specials_half((lane + 8) & 15));
  return x;
}
