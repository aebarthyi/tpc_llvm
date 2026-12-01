//===-- tpc-lane.h - Lane moves within a TPC vector ---------------*- C -*-===//
//
// Lane moves: broadcast one element, rotate the elements up or down, and swap
// each element with the one whose index differs by a given xor. Included by
// tpc-special.h.
//
// A vector is 4 dual groups of 64 bytes, each dual group 2 groups of 32 bytes.
// Each function moves the elements within the dual groups with one SHUFFLE,
// then whole dual groups with MOV_DUAL_GROUP, as Habana's compiler does; for
// an element, shift or xor outside the vector the results are those of that
// same sequence (of Habana's -O2 code for a run-time N where Habana's own -O
// levels disagree, see shift_down). The sequence depends only on the element
// size, so each size has one implementation on its signed integer type, and
// every element type of that size reinterprets its bits: no float operation
// touches the data, so NaN, infinities and denormals pass unchanged.
//
// The code of these functions is in the TPC function library
// (tpclib/library/tpc-lane.c), which the driver links into gaudi2 kernels:
// a kernel compiles only the functions it calls.

#if defined(__gaudi2__) && !defined(TPC_LANE_H_INCLUDED)
#define TPC_LANE_H_INCLUDED

// v_broadcast_element_<t>(x, N): every element is x[N % elements], for any N.
// v_element_shift_up_<t>(x, N): element i is x[(i - N) % elements], and
// v_element_shift_down_<t>(x, N): x[(i + N) % elements], for N in
// 0..elements (other N give what Habana's compiler gives, not a rotation).
// v_element_shift_xor_<t>(x, N): element i is x[i ^ (N % elements)], for any
// N. (% here is the low bits of N; elements is 64, 128 or 256.)
// v_broadcast_element_f32 and v_element_shift_up_f32 are in tpc-special.h.

int64 v_broadcast_element_i32(int64 x, int N);
uint64 v_broadcast_element_u32(uint64 x, int N);
short128 v_broadcast_element_i16(short128 x, int N);
ushort128 v_broadcast_element_u16(ushort128 x, int N);
bfloat128 v_broadcast_element_bf16(bfloat128 x, int N);
half128 v_broadcast_element_f16(half128 x, int N);
char256 v_broadcast_element_i8(char256 x, int N);
uchar256 v_broadcast_element_u8(uchar256 x, int N);
minifloat256 v_broadcast_element_f8_143(minifloat256 x, int N);
minihalf256 v_broadcast_element_f8_152(minihalf256 x, int N);
int64 v_element_shift_up_i32(int64 x, int N);
uint64 v_element_shift_up_u32(uint64 x, int N);
short128 v_element_shift_up_i16(short128 x, int N);
ushort128 v_element_shift_up_u16(ushort128 x, int N);
bfloat128 v_element_shift_up_bf16(bfloat128 x, int N);
half128 v_element_shift_up_f16(half128 x, int N);
char256 v_element_shift_up_i8(char256 x, int N);
uchar256 v_element_shift_up_u8(uchar256 x, int N);
int64 v_element_shift_down_i32(int64 x, int N);
uint64 v_element_shift_down_u32(uint64 x, int N);
float64 v_element_shift_down_f32(float64 x, int N);
short128 v_element_shift_down_i16(short128 x, int N);
ushort128 v_element_shift_down_u16(ushort128 x, int N);
bfloat128 v_element_shift_down_bf16(bfloat128 x, int N);
half128 v_element_shift_down_f16(half128 x, int N);
char256 v_element_shift_down_i8(char256 x, int N);
uchar256 v_element_shift_down_u8(uchar256 x, int N);
int64 v_element_shift_xor_i32(int64 x, int N);
uint64 v_element_shift_xor_u32(uint64 x, int N);
float64 v_element_shift_xor_f32(float64 x, int N);
short128 v_element_shift_xor_i16(short128 x, int N);
ushort128 v_element_shift_xor_u16(ushort128 x, int N);
bfloat128 v_element_shift_xor_bf16(bfloat128 x, int N);
half128 v_element_shift_xor_f16(half128 x, int N);
char256 v_element_shift_xor_i8(char256 x, int N);
uchar256 v_element_shift_xor_u8(uchar256 x, int N);

#endif // __gaudi2__
