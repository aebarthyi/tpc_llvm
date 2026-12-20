// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DFOUR_F32_BF16 | FileCheck %s --check-prefix=X2
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DONE_F32_BF16 | FileCheck %s --check-prefix=KEEP
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DU32_U8 | FileCheck %s --check-prefix=X4
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DU32_U8 -DNO_LOOP | FileCheck %s --check-prefix=KEEP
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DU32_U8 -DRM=SW_SR | FileCheck %s --check-prefix=KEEP

// In a loop, a linear conversion to narrower elements is one convert of all
// lanes, a SHUFFLE and moves (TPCLinearNarrowing.cpp), with the control of the
// SHUFFLE made before the loop. Each source vector used to take its own
// convert, two PACKs and moves.
//
// The old sequence stays outside of loops, where the control costs more than
// it saves; for a single conversion to half the width, whose longer chain of
// dependent instructions costs more; and with stochastic rounding, where the
// order of the converts decides which random number a lane takes.

#ifndef RM
#define RM SW_RHNE
#endif

void main(tensor in, tensor out, tensor ctl, int rows) {
  // A shuffle of each result, so that no conversion folds into a store.
  const uchar256 last = v_u8_ld_tnsr_b((int5){0}, ctl);
#ifdef NO_LOOP
  const int r = 0;
#else
  for (int r = 0; r < rows; r++)
#endif
  {
#ifdef U32_U8
    uint256 x;
    x.v1 = v_u32_ld_tnsr_b((int5){0, r}, in) + 1;
    x.v2 = v_u32_ld_tnsr_b((int5){64, r}, in) + 3;
    x.v3 = v_u32_ld_tnsr_b((int5){128, r}, in) + 5;
    x.v4 = v_u32_ld_tnsr_b((int5){192, r}, in) + 7;
    const uchar256 y = convert_uint256_to_uchar256(x, RM | SW_LINEAR);
    v_u8_st_tnsr((int5){0, r}, out, v_u8_shuffle_b(y, last, 0, 0));
#else
#define CONVERT(I)                                                             \
  {                                                                            \
    float128 x;                                                                \
    x.v1 = v_f32_ld_tnsr_b((int5){128 * I, r}, in) + 1.0f;                     \
    x.v2 = v_f32_ld_tnsr_b((int5){128 * I + 64, r}, in) + 3.0f;                \
    const bfloat128 y = convert_float128_to_bfloat128(x, RM | SW_LINEAR);      \
    v_u8_st_tnsr((int5){256 * I, r}, out,                                      \
                 v_u8_shuffle_b((uchar256)y, last, 0, 0));                     \
  }
    CONVERT(0)
#ifdef FOUR_F32_BF16
    CONVERT(1)
    CONVERT(2)
    CONVERT(3)
#endif
#endif
  }
}

// X2-LABEL:    main:
// X2-NOT:      {{[[:space:]]pack\.}}
// X2:          convert.f32 all_lanes target_type=bf16
// X2-NOT:      {{[[:space:]]pack\.}}
// X2:          halt

// X4-LABEL:    main:
// X4-NOT:      {{[[:space:]]pack\.}}
// X4:          convert.u32 all_lanes target_type=uint8
// X4-NOT:      {{[[:space:]]pack\.}}
// X4:          halt

// KEEP-LABEL:  main:
// KEEP-NOT:    all_lanes
// KEEP:        {{[[:space:]]pack\.}}
// KEEP-NOT:    all_lanes
// KEEP:        halt
