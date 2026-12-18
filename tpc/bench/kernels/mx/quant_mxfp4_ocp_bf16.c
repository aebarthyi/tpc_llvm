// quant_mxfp4_bf16 with the OCP MX scale rule: 2^(floor(log2(amax)) - 2), the
// largest power of two not above amax over 4 (2^emax of e2m1fn). Values up to
// 8 times the scale saturate at 6.
//
// BENCH: arch gaudi2
// BENCH: in  bf16 7168 64
// BENCH: out u8   3584 64
// BENCH: out u8   224  64
// BENCH: index-space 1 64

#define SCALE(amax) mx_scale_floor_bf16(amax, 2)
#include "quant_mxfp4_bf16.c"
