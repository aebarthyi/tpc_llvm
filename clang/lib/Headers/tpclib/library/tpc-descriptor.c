//===-- tpc-descriptor.c - The code of tpc-descriptor.h -----------*- C -*-===//
//
// The functions that tpc-descriptor.h declares, part of the TPC function library
// (tpc-library-gaudi2.c includes this file).

#define __TPC_DESC(t, offset) (c_tensors_base + (t) * c_tensor_desc_size + (offset))
#define __TPC_DESC_BASE_LOW          0x0U
#define __TPC_DESC_BASE_HIGH         0x4U
#define __TPC_DESC_CONFIG            0xcU
#define __TPC_DESC_SIZE_STRIDE_HIGH  0x3cU

// Bits of the configuration that config_add_one_dim keeps: the data type and
// the fields at bit 13 and bits 19-26.
#define __TPC_CONFIG_KEEP            0x07f8200fU

/////////////////////////////////// BASE ADDRESS //////////////////////////////////////////////////

__attribute__((always_inline)) unsigned int get_tensor_base_addr_low(int a) {
  return s_u32_ld_l(__TPC_DESC(a, __TPC_DESC_BASE_LOW), SW_MMIO);
}

__attribute__((always_inline)) unsigned int get_tensor_base_addr_high(int a) {
  return s_u32_ld_l(__TPC_DESC(a, __TPC_DESC_BASE_HIGH), SW_MMIO);
}

__attribute__((always_inline)) void set_tensor_base_addr_low(int a, unsigned int value) {
  s_u32_st_l(__TPC_DESC(a, __TPC_DESC_BASE_LOW), value, SW_MMIO);
}

__attribute__((always_inline)) void set_tensor_base_addr_high(int a, unsigned int value) {
  s_u32_st_l(__TPC_DESC(a, __TPC_DESC_BASE_HIGH), value, SW_MMIO);
}

/////////////////////////////////// CONFIGURATION /////////////////////////////////////////////////

__attribute__((always_inline)) unsigned get_tensor_config(int idx) {
  return s_u32_ld_l(__TPC_DESC(idx, __TPC_DESC_CONFIG), SW_MMIO);
}

__attribute__((always_inline)) void set_tensor_config(int idx, unsigned configuration) {
  s_u32_st_l(__TPC_DESC(idx, __TPC_DESC_CONFIG), configuration, SW_MMIO);
}

__attribute__((always_inline)) unsigned get_tensor_data_type(tensor t) {
  return get_tensor_config(t) & 0xfU;
}

__attribute__((always_inline)) unsigned get_tensor_dims(tensor t) {
  return s_u32_find_first((get_tensor_config(t) >> 8) & 0x1fU,
                          SW_FIND_ZERO | SW_LSB);
}

__attribute__((always_inline)) unsigned get_tensor_valid_dims(tensor t) {
  return s_u32_find_first((get_tensor_config(t) >> 8) & 0x1fU,
                          SW_FIND_ZERO | SW_LSB);
}

__attribute__((always_inline)) unsigned get_tensor_last_dim(tensor t) {
  return (get_tensor_config(t) >> 16) & 0x7U;
}

__attribute__((always_inline)) void set_tensor_last_dim(tensor t, unsigned d) {
  set_tensor_config(t, (get_tensor_config(t) & ~0x70000U) | (d << 16));
}

__attribute__((always_inline)) unsigned config_add_one_dim(unsigned configuration) {
  const unsigned last = s_u32_min((configuration >> 16) & 0x7U, 3U) + 1U;
  return (configuration & __TPC_CONFIG_KEEP) |
         ((configuration << 1) & 0x1e00U) | 0x100U | (last << 16);
}

__attribute__((always_inline)) void transpose_tensor_2_dims(tensor t, unsigned d0, unsigned d1) {
  const unsigned size0 = get_dim_size(t, d0);
  const unsigned stride0 = get_dim_stride(t, d0);
  const unsigned size1 = get_dim_size(t, d1);
  const unsigned stride1 = get_dim_stride(t, d1);
  set_dim_size(t, d0, size1);
  set_dim_stride(t, d0, stride1);
  set_dim_size(t, d1, size0);
  set_dim_stride(t, d1, stride0);
  unsigned last = get_tensor_last_dim(t);
  last = last == d0 ? d1 : last;
  last = last == d1 ? d0 : last;
  set_tensor_last_dim(t, last);
}

/////////////////////////////////// LONG SIZE / STRIDE ////////////////////////////////////////////

#define __TPC_SIZE_STRIDE_HIGH(a, dim) (__TPC_DESC(a, __TPC_DESC_SIZE_STRIDE_HIGH) + (dim) * 4U)

__attribute__((always_inline)) long get_long_dim_size(int a, unsigned int dim) {
  const unsigned long high = s_u32_ld_l(__TPC_SIZE_STRIDE_HIGH(a, dim), SW_MMIO) >> 15;
  return (long)((high << 32) | get_dim_size(a, dim));
}

__attribute__((always_inline)) long get_long_dim_stride(int a, unsigned int dim) {
  const unsigned long high = s_u32_ld_l(__TPC_SIZE_STRIDE_HIGH(a, dim), SW_MMIO) & 0xfffU;
  return (long)((high << 32) | get_dim_stride(a, dim));
}

__attribute__((always_inline)) void set_long_dim_size(int a, unsigned int dim, long val) {
  set_dim_size(a, dim, (unsigned)val);
  s_u32_st_l(__TPC_SIZE_STRIDE_HIGH(a, dim), (unsigned)((unsigned long)val >> 32) & 0xfffU, SW_MMIO);
}

__attribute__((always_inline)) void set_long_dim_stride(int a, unsigned int dim, long val) {
  set_dim_stride(a, dim, (unsigned)val);
  s_u32_st_l(__TPC_SIZE_STRIDE_HIGH(a, dim), (unsigned)((unsigned long)val >> 32) & 0xfffU, SW_MMIO);
}

#undef __TPC_SIZE_STRIDE_HIGH

/////////////////////////////////// GEN_ADDR_B ////////////////////////////////////////////////////

// The address of element (2 * inx[0], inx[1], ...) of a tensor, for 64-bit
// elements kept as pairs of 32-bit elements. As in Habana's library, the
// switches, income, predicate and polarity are not used.
#define __TPC_UNUSED __attribute__((unused))
__attribute__((always_inline)) __global void * gen_addr_b(int5 inx, signed char tensor, __TPC_UNUSED int switches, __TPC_UNUSED __global void *income, __TPC_UNUSED bool predicate, __TPC_UNUSED bool polarity) {
  inx[0] = inx[0] * 2;
  return gen_addr(inx, tensor, 0, 0, 1, 0);
}
#undef __TPC_UNUSED

/////////////////////////////////// NF4 ///////////////////////////////////////////////////////////

// NF4 (4-bit normal float) to f32 and bf16 by table lookup; the ids are those
// of the tables Habana's library uses. The input as income saves a MOV: the
// result takes the input's register.
#define __TPC_FID_NF4_F32   455
#define __TPC_FID_NF4_BF16  456

__attribute__((always_inline)) float64 cast_packed_nf4_to_f32(uint64 val) {
  return v_f32_lookup(val, __TPC_FID_NF4_F32, 0, 0, 1, 0);
}

__attribute__((always_inline)) bfloat128 cast_packed_nf4_to_bf16(ushort128 val) {
  return v_bf16_lookup_1c(val, __TPC_FID_NF4_BF16, SW_BV16, (bfloat128)val, 1, 0);
}

/////////////////////////////////// SHUFFLE MAPS //////////////////////////////////////////////////

// MOV_DUAL_GROUP ALL with every dual group taking dual group 0, all groups
// written.
#define __TPC_MDG_ALL_FROM_DG0                                                  \
  (SW_WR_LOWER_GROUP0 | SW_WR_UPPER_GROUP0 | SW_WR_LOWER_GROUP1 |               \
   SW_WR_UPPER_GROUP1 | SW_WR_LOWER_GROUP2 | SW_WR_UPPER_GROUP2 |               \
   SW_WR_LOWER_GROUP3 | SW_WR_UPPER_GROUP3)

__attribute__((always_inline)) shuffle_mask_results_t gen_shuffle_map_32bit_nolut() {
  return __tpc_reduce_maps_32bit();
}

__attribute__((always_inline)) shuffle_mask_results_t gen_shuffle_map_16bit_nolut() {
  return __tpc_reduce_maps_16bit();
}

__attribute__((always_inline)) shuffle_mask_results_t gen_shuffle_map_8bit_nolut() {
  return __tpc_reduce_maps_8bit();
}

__attribute__((always_inline)) uchar256 gnrt_switch_even_and_odd_elements_dg_ptrn_32bit() {
  const uint64 lane = read_lane_id_4b_b();
  uint64 x = (lane ^ 1) * 0x01010101U + 0x80808080U;
  x = v_u32_add_vb(x, 0x18181818U, 0, x, v_u32_cmp_geq_b(lane, 8), 0);
  x = v_u32_mov_dual_group_all_b(x, 0xffffffff, 0, 0, 0, 0, __TPC_MDG_ALL_FROM_DG0, x, 1, 0);
  return (uchar256)x;
}

__attribute__((always_inline)) uchar256 gnrt_switch_even_and_odd_elements_dg_ptrn_16bit() {
  const bool256 even = v_i1_mov_flavor_b(0x33333333, 8, 0, (bool256){0}, 1, 0);
  const ushort128 lane = read_lane_id_2b_b();
  ushort128 x = v_u16_shl_b(lane, 8) + lane + 0x8181;
  x = v_u16_sub_vb(x, 0x0202, 0, x, to_bool128(even), 1);
  x = v_u16_add_vb(x, 0x1010, 0, x, v_u16_cmp_geq_b(lane, 16), 0);
  x = v_u16_mov_dual_group_all_b(x, 0xffffffff, 0, 0, 0, 0, __TPC_MDG_ALL_FROM_DG0, x, 1, 0);
  return (uchar256)x;
}

#undef __TPC_MDG_ALL_FROM_DG0
#undef __TPC_FID_NF4_BF16
#undef __TPC_FID_NF4_F32
#undef __TPC_CONFIG_KEEP
#undef __TPC_DESC_SIZE_STRIDE_HIGH
#undef __TPC_DESC_CONFIG
#undef __TPC_DESC_BASE_HIGH
#undef __TPC_DESC_BASE_LOW
#undef __TPC_DESC

