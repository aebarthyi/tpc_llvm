//===-- tpc-descriptor.h - Tensor descriptors and shuffle maps ----*- C -*-===//
//
// Tensor-descriptor accessors and shuffle-pattern helpers. Included by
// tpc-special.h.
//
// The descriptor of tensor t is 0x50 bytes of configuration space at
// c_tensors_base + t * c_tensor_desc_size, read and written with ld_l/st_l
// and the MMIO switch:
//   0x00  base address, low word         0x0c  configuration
//   0x04  base address, high word        0x10  size, stride of dim 0..4
//   0x08  pad value                            (8 bytes per dim)
//   0x38  hw prefetch stride             0x3c  high bits of size and stride
//                                              of dim 0..4 (4 bytes per dim)
// Configuration: data type in bits 0-3, valid-dims mask in bits 8-12, last
// dim in bits 16-18; bits 13 and 19-26 are other fields.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-descriptor.c), which the driver links into gaudi2
// kernels: a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_DESCRIPTOR_H_INCLUDED)
#define TPC_DESCRIPTOR_H_INCLUDED

#include "tpc-reduce.h"

unsigned int get_tensor_base_addr_low(int a);
unsigned int get_tensor_base_addr_high(int a);
void set_tensor_base_addr_low(int a, unsigned int value);
void set_tensor_base_addr_high(int a, unsigned int value);
unsigned get_tensor_config(int idx);
void set_tensor_config(int idx, unsigned configuration);

// The data-type field of the configuration.
unsigned get_tensor_data_type(tensor t);

// The number of dims: the position of the lowest clear bit of the valid-dims
// mask (5 when all five dims are valid).
unsigned get_tensor_dims(tensor t);

// Same as get_tensor_dims, as in Habana's library.
unsigned get_tensor_valid_dims(tensor t);
unsigned get_tensor_last_dim(tensor t);

// Write d to the last-dim field. As in Habana's library, d is not masked: a d
// above 7 also sets bits above the field.
void set_tensor_last_dim(tensor t, unsigned d);

// A configuration with one more dim in front: the valid-dims mask shifted up
// with dim 0 valid, the last dim one higher (at most 4). Bits that are not a
// field of the configuration are cleared.
unsigned config_add_one_dim(unsigned configuration);

// Swap the size and stride of dims d0 and d1. The last dim becomes d0 when it
// was d1 and stays d0 when it was d0, as in Habana's library.
void transpose_tensor_2_dims(tensor t, unsigned d0, unsigned d1);

// Size and stride of a dim with more than 32 bits: a size has 17 more bits in
// bits 15-31 of the dim's word at 0x3c, a stride 12 more bits in bits 0-11.
// A set writes bits 32-43 of the value to bits 0-11 of that word and clears
// the rest of it, for a size too, as in Habana's library (so a size set
// above 32 bits does not read back).
long get_long_dim_size(int a, unsigned int dim);
long get_long_dim_stride(int a, unsigned int dim);
void set_long_dim_size(int a, unsigned int dim, long val);
void set_long_dim_stride(int a, unsigned int dim, long val);
__global void *gen_addr_b(int5 inx, signed char tensor, int switches,
                           __global void *income, bool predicate,
                           bool polarity);
float64 cast_packed_nf4_to_f32(uint64 val);
bfloat128 cast_packed_nf4_to_bf16(ushort128 val);

// Shuffle controls for reductions without a LUT (lut4 and lut5 are zero
// where the element size needs fewer maps): those of tpc-reduce.h.
shuffle_mask_results_t gen_shuffle_map_32bit_nolut();
shuffle_mask_results_t gen_shuffle_map_16bit_nolut();
shuffle_mask_results_t gen_shuffle_map_8bit_nolut();

// MOV_DUAL_GROUP ALL controls that swap each pair of neighbouring 32-bit
// elements. Only dual group 0 (lanes 0-15) matters, the MOV_DUAL_GROUP copies
// it to the others; there each lane is 0x80 + (lane ^ 1) in every byte, plus
// 0x18 from lane 8 on. Habana's library counts the lane up to 15 with 15
// compares instead; the result is the same.
uchar256 gnrt_switch_even_and_odd_elements_dg_ptrn_32bit();

// Same for 16-bit elements.
uchar256 gnrt_switch_even_and_odd_elements_dg_ptrn_16bit();

#endif // __gaudi2__
