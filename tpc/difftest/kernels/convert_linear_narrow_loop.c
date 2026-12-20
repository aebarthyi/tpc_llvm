// Linear conversions to narrower elements in a loop, of vectors the kernel
// computed and with a shuffle after them, so that they fold into neither loads
// nor stores: one convert of all lanes, a shuffle by a control made before the
// loop, and moves (TPCLinearNarrowing.cpp). Those to half the width are only
// done so with four or more of them in a block.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u8 256 64
// DIFFTEST: in  u8 256 64
// DIFFTEST: out u8 256 16
// DIFFTEST: out u8 256 4 16
// DIFFTEST: out u8 256 4 16
// DIFFTEST: index-space 1

#define OUT(T, I, V)                                                           \
  o[1] = I;                                                                    \
  v_u8_st_tnsr(o, T, v_u8_shuffle_b((uchar256)(V), rev, 0, 0));

void main(tensor in, tensor key, tensor x4, tensor x2wide, tensor x2narrow) {
  const uchar256 rev = 0x80 | (63 - (V_LANE_ID_8 & 63));
  for (int r = 0; r < 16; r++) {
    uint256 w;
    int5 c = {0, 4 * r, 0, 0, 0};
    w.v1 = (uint64)(v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key));
    c[1]++;
    w.v2 = (uint64)(v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key));
    c[1]++;
    w.v3 = (uint64)(v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key));
    c[1]++;
    w.v4 = (uint64)(v_u8_ld_tnsr_b(c, in) ^ v_u8_ld_tnsr_b(c, key));

    // Small enough not to saturate in every lane.
    uint256 q;
    q.v1 = w.v1 >> 23;
    q.v2 = w.v2 >> 24;
    q.v3 = w.v3 >> 25;
    q.v4 = w.v4 >> 22;
    c[1] = r;
    v_u8_st_tnsr(c, x4, v_u8_shuffle_b(convert_uint256_to_uchar256(q, SW_LINEAR), rev, 0, 0));

    int5 o = {0, 0, r, 0, 0};
    uint128 u;
    u.v1 = w.v1 >> 15;
    u.v2 = w.v2 >> 16;
    OUT(x2wide, 0, convert_uint128_to_ushort128(u, SW_LINEAR))
    int128 i;
    i.v1 = (int64)w.v3 >> 15;
    i.v2 = (int64)w.v4 >> 16;
    OUT(x2wide, 1, convert_int128_to_short128(i, SW_LINEAR))
    float128 f;
    f.v1 = (float64)w.v1;
    f.v2 = (float64)w.v4;
    OUT(x2wide, 2, convert_float128_to_bfloat128(f, SW_LINEAR))
    f.v1 = (float64)w.v2;
    OUT(x2wide, 3, convert_float128_to_bfloat128(f, SW_RZ | SW_LINEAR))

    ushort256 s;
    s.v1 = (ushort128)w.v1 >> 7;
    s.v2 = (ushort128)w.v2 >> 8;
    OUT(x2narrow, 0, convert_ushort256_to_uchar256(s, SW_LINEAR))
    short256 t;
    t.v1 = (short128)w.v3 >> 7;
    t.v2 = (short128)w.v4 >> 8;
    OUT(x2narrow, 1, convert_short256_to_char256(t, SW_LINEAR))
    bfloat256 b;
    b.v1 = (bfloat128)w.v3;
    b.v2 = (bfloat128)w.v4;
    OUT(x2narrow, 2, convert_bfloat256_to_minihalf256(b, SW_LINEAR))
    OUT(x2narrow, 3, convert_bfloat256_to_minifloat256(b, SW_LINEAR))
  }
}
