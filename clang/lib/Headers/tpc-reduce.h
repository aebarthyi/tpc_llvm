//===-- tpc-reduce.h - Whole-vector reductions --------------------*- C -*-===//
//
// Reductions over all elements of a vector, beyond the ones in
// tpc-reduction_functions_core.h, included by tpc-special.h: _nolut forms
// that compute their shuffle maps instead of loading them from LUT,
// _nolut_noshuffle forms that take the maps from the caller, a pair form
// (x2), a bf16 sum in f32, i32 with saturation, i16 add and the 8-bit float
// types. Every element of the result holds the reduced value.
//
// All of them combine the elements in one order, the order of Habana's
// compiler (and of the base reductions): x op= its partner dual group (0<->1,
// 2<->3), then (0<->2, 1<->3), then its partner group, then one shuffle step
// per map, partners 1, 2, 4, ... elements apart inside the group. So a float
// result is the same bit for bit as Habana's.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-reduce.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_REDUCE_H_INCLUDED)
#define TPC_REDUCE_H_INCLUDED

// The shuffle maps of a reduction. Map n moves to each element its partner
// 2^(n-1) elements away in the same group. 32-bit types use lut1..lut3,
// 16-bit types lut1..lut4, 8-bit types lut1..lut5.
typedef struct _shuffle_mask_results_t {
  uchar256 lut1;
  uchar256 lut2;
  uchar256 lut3;
  uchar256 lut4;
  uchar256 lut5;
} shuffle_mask_results_t;

float64 v_f32_reduce_nolut_add(float64 x);
float64 v_f32_reduce_nolut_mul(float64 x);
float64 v_f32_reduce_nolut_min(float64 x);
float64 v_f32_reduce_nolut_max(float64 x);
float64 v_f32_reduce_nolut_noshuffle_add(float64 x,
                                         shuffle_mask_results_t mask);
float64 v_f32_reduce_nolut_noshuffle_mul(float64 x,
                                         shuffle_mask_results_t mask);
float64 v_f32_reduce_nolut_noshuffle_min(float64 x,
                                         shuffle_mask_results_t mask);
float64 v_f32_reduce_nolut_noshuffle_max(float64 x,
                                         shuffle_mask_results_t mask);
float128 v_f32_reduce_x2_add(float64 a, float64 b);
float128 v_f32_reduce_x2_nolut_add(float64 a, float64 b);
int64 v_i32_reduce_add_sat(int64 x);
int64 v_i32_reduce_nolut_add(int64 x);
int64 v_i32_reduce_nolut_min(int64 x);
int64 v_i32_reduce_nolut_max(int64 x);
int64 v_i32_reduce_nolut_noshuffle_add(int64 x, shuffle_mask_results_t mask);
int64 v_i32_reduce_nolut_noshuffle_min(int64 x, shuffle_mask_results_t mask);
int64 v_i32_reduce_nolut_noshuffle_max(int64 x, shuffle_mask_results_t mask);
uint64 v_u32_reduce_nolut_add(uint64 x);
uint64 v_u32_reduce_nolut_noshuffle_add(uint64 x, shuffle_mask_results_t mask);
bfloat128 v_bf16_reduce_nolut_add(bfloat128 x);
bfloat128 v_bf16_reduce_nolut_min(bfloat128 x);
bfloat128 v_bf16_reduce_nolut_max(bfloat128 x);
bfloat128 v_bf16_reduce_nolut_noshuffle_add(bfloat128 x,
                                            shuffle_mask_results_t mask);
bfloat128 v_bf16_reduce_nolut_noshuffle_min(bfloat128 x,
                                            shuffle_mask_results_t mask);
bfloat128 v_bf16_reduce_nolut_noshuffle_max(bfloat128 x,
                                            shuffle_mask_results_t mask);

// The sum of the 128 elements in f32: each converted exactly, the two halves
// added elementwise, then the f32 sum.
float64 v_bf16_reduce_to_f32_nolut_add(bfloat128 x);
half128 v_f16_reduce_nolut_add(half128 x);
half128 v_f16_reduce_nolut_min(half128 x);
half128 v_f16_reduce_nolut_max(half128 x);
half128 v_f16_reduce_nolut_noshuffle_add(half128 x,
                                         shuffle_mask_results_t mask);
half128 v_f16_reduce_nolut_noshuffle_min(half128 x,
                                         shuffle_mask_results_t mask);
half128 v_f16_reduce_nolut_noshuffle_max(half128 x,
                                         shuffle_mask_results_t mask);
short128 v_i16_reduce_add(short128 x);
short128 v_i16_reduce_nolut_add(short128 x);
short128 v_i16_reduce_nolut_min(short128 x);
short128 v_i16_reduce_nolut_max(short128 x);
short128 v_i16_reduce_nolut_noshuffle_add(short128 x,
                                          shuffle_mask_results_t mask);
short128 v_i16_reduce_nolut_noshuffle_min(short128 x,
                                          shuffle_mask_results_t mask);
short128 v_i16_reduce_nolut_noshuffle_max(short128 x,
                                          shuffle_mask_results_t mask);
ushort128 v_u16_reduce_nolut_add(ushort128 x);
ushort128 v_u16_reduce_nolut_noshuffle_add(ushort128 x,
                                           shuffle_mask_results_t mask);
char256 v_i8_reduce_nolut_min(char256 x);
char256 v_i8_reduce_nolut_max(char256 x);
char256 v_i8_reduce_nolut_noshuffle_min(char256 x, shuffle_mask_results_t mask);
char256 v_i8_reduce_nolut_noshuffle_max(char256 x, shuffle_mask_results_t mask);
uchar256 v_u8_reduce_nolut_min(uchar256 x);
uchar256 v_u8_reduce_nolut_max(uchar256 x);
uchar256 v_u8_reduce_nolut_noshuffle_min(uchar256 x,
                                         shuffle_mask_results_t mask);
uchar256 v_u8_reduce_nolut_noshuffle_max(uchar256 x,
                                         shuffle_mask_results_t mask);
minifloat256 v_f8_reduce_min(minifloat256 x);
minifloat256 v_f8_reduce_max(minifloat256 x);
minifloat256 v_f8_reduce_nolut_min(minifloat256 x);
minifloat256 v_f8_reduce_nolut_max(minifloat256 x);
minihalf256 v_h8_reduce_min(minihalf256 x);
minihalf256 v_h8_reduce_max(minihalf256 x);
minihalf256 v_h8_reduce_nolut_min(minihalf256 x);
minihalf256 v_h8_reduce_nolut_max(minihalf256 x);

#endif // __gaudi2__
