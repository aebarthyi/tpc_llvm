// Philox2x32 helpers. Per row y:
//  - philox_gen_seed_v64i32 for four scalar (key, index) pairs, index + y;
//  - init_philox2x32_v128i32 of a seed vector (lanes 0-2 forced to 0,
//    0xFFFFFFFF, 1);
//  - update_philox2x32_v128i32 chained four times from that counter, with key
//    indices whose lanes 0-3 are 0, 1, 0xFFFFFFFF, 0x80000000;
//  - one update from a raw counter whose low word is 0xFFFFFFFF in lanes 0-7
//    (carry with key index 0, 1, ...) and whose high word is 0xFFFFFFFF in
//    lanes 4-11 (the high word wraps).
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 6
// DIFFTEST: in  u32 64 6
// DIFFTEST: in  u32 128 6
// DIFFTEST: out u32 256 6
// DIFFTEST: out u32 128 6
// DIFFTEST: out u32 512 6
// DIFFTEST: out u32 128 6
// DIFFTEST: index-space 1 6
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar u32 0xFFFFFFFF
// DIFFTEST: scalar u32 0xFFFFFFFF
// DIFFTEST: scalar u32 0x9E3779B9
// DIFFTEST: scalar i32 0x4000000
// DIFFTEST: scalar i32 0x12345678
// DIFFTEST: scalar i32 -1000

#define SET(v, ln, val) v = v_u32_sel_eq_u32_b(lane, ln, val, v)

void main(tensor seeds, tensor key_indices, tensor counters, tensor gen_out,
          tensor init_out, tensor update_out, tensor raw_out, int k0, int i0,
          int k1, int i1, int k2, int i2, int k3, int i3) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int5 c = {0, 0, 0, 0, 0};
  const uint64 lane = V_LANE_ID_32;

  for (int y = start[1]; y < end[1]; y++) {
    c[1] = y;

    c[0] = 0;
    v_u32_st_tnsr(c, gen_out, philox_gen_seed_v64i32(k0, i0 + y));
    c[0] = 64;
    v_u32_st_tnsr(c, gen_out, philox_gen_seed_v64i32(k1, i1 + y));
    c[0] = 128;
    v_u32_st_tnsr(c, gen_out, philox_gen_seed_v64i32(k2, i2 + y));
    c[0] = 192;
    v_u32_st_tnsr(c, gen_out, philox_gen_seed_v64i32(k3, i3 + y));

    c[0] = 0;
    uint64 seed = v_u32_ld_tnsr_b(c, seeds);
    SET(seed, 0, 0);
    SET(seed, 1, 0xFFFFFFFF);
    SET(seed, 2, 1);
    uint64 key_index = v_u32_ld_tnsr_b(c, key_indices);
    SET(key_index, 0, 0);
    SET(key_index, 1, 1);
    SET(key_index, 2, 0xFFFFFFFF);
    SET(key_index, 3, 0x80000000);

    uint128 ctr = init_philox2x32_v128i32(seed);
    v_u32_st_tnsr(c, init_out, ctr.v1);
    c[0] = 64;
    v_u32_st_tnsr(c, init_out, ctr.v2);

    for (int n = 0; n < 4; n++) {
      ctr = update_philox2x32_v128i32(seed, key_index, ctr);
      c[0] = n * 128;
      v_u32_st_tnsr(c, update_out, ctr.v1);
      c[0] = n * 128 + 64;
      v_u32_st_tnsr(c, update_out, ctr.v2);
    }

    uint128 raw;
    c[0] = 0;
    raw.v1 = v_u32_ld_tnsr_b(c, counters);
    c[0] = 64;
    raw.v2 = v_u32_ld_tnsr_b(c, counters);
    for (int ln = 0; ln < 8; ln++)
      raw.v1 = v_u32_sel_eq_u32_b(lane, ln, 0xFFFFFFFF, raw.v1);
    for (int ln = 4; ln < 12; ln++)
      raw.v2 = v_u32_sel_eq_u32_b(lane, ln, 0xFFFFFFFF, raw.v2);
    raw = update_philox2x32_v128i32(seed, key_index, raw);
    c[0] = 0;
    v_u32_st_tnsr(c, raw_out, raw.v1);
    c[0] = 64;
    v_u32_st_tnsr(c, raw_out, raw.v2);
  }
}
