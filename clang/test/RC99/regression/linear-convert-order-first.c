// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='STORE2(u16, convert_uchar256_to_ushort256(x, SW_LINEAR))' | FileCheck %s --check-prefix=B8TO16
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='STORE4(f32, convert_minifloat256_to_float256(*(minifloat256 *)&x, SW_LINEAR))' | FileCheck %s --check-prefix=B8TO32
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='STORE2(f32, convert_bfloat128_to_float128(*(bfloat128 *)&x, SW_LINEAR))' | FileCheck %s --check-prefix=B16TO32
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='v_f32_st_tnsr(c, out, convert_bfloat128_to_float128(*(bfloat128 *)&x, SW_LINEAR).v2)' | FileCheck %s --check-prefix=ONE16
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='v_i16_st_tnsr(c, out, convert_char256_to_short256(*(char256 *)&x, SW_LINEAR).v1)' | FileCheck %s --check-prefix=ONE8
// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o - -DBODY='v_u32_st_tnsr(c, out, convert_uchar256_to_uint256(x, SW_LINEAR).v3)' | FileCheck %s --check-prefix=ONE32

// A linear conversion to wider elements puts its source in order with moves
// and then needs a single convert of all lanes, which leaves every vector in
// linear order. Each vector used to take its own convert and moves. With one
// vector used, only its elements are unpacked and converted.

#define STORE2(T, E) { const __auto_type r = E; v_##T##_st_tnsr(c, out, r.v1); c[1] = 1; v_##T##_st_tnsr(c, out, r.v2); }
#define STORE4(T, E) { const __auto_type r = E; v_##T##_st_tnsr(c, out, r.v1); c[1] = 1; v_##T##_st_tnsr(c, out, r.v2); c[1] = 2; v_##T##_st_tnsr(c, out, r.v3); c[1] = 3; v_##T##_st_tnsr(c, out, r.v4); }

void main(tensor in, tensor key, tensor out) {
  int5 c = {0};
  uchar256 x = v_u8_ld_tnsr_b(c, in);
  // So that the conversion does not fold into the load.
  x = v_u8_shuffle_b(x, v_u8_ld_tnsr_b(c, key), 0, x);
  BODY;
}

// B8TO16-DAG:     mov_g g_en=0b11 dg_en=0b1111
// B8TO16-DAG:     mov_dg all sdg0=0 sdg1=2 sdg2=1 sdg3=3
// B8TO16-DAG:     mov_dg all sdg0=2 sdg1=0 sdg2=3 sdg3=1
// B8TO16:         unpack.u8 source_group=0 element_stride=2 group_half=0 unpack_lane=0
// B8TO16:         unpack.u8 source_group=1 element_stride=2 group_half=1 unpack_lane=1
// B8TO16-NOT:     unpack
// B8TO16:         convert.u8 all_lanes target_type=uint16
// B8TO16-NOT:     {{convert|mov_dg|mov_g}}
// B8TO16:         halt

// B8TO32:         mov_g g_en=0b11 dg_en=0b1111
// B8TO32:         mov_dg all sdg0=1 sdg1=0 sdg2=3 sdg3=2
// B8TO32-COUNT-2: unpack.u8
// B8TO32-COUNT-2: unpack.u16
// B8TO32-COUNT-2: mov_dg unpack
// B8TO32:         convert.f8_143 all_lanes target_type=fp32
// B8TO32-NOT:     {{convert|mov_dg|mov_g}}
// B8TO32:         halt

// B16TO32:         unpack.u16 source_group=0
// B16TO32:         unpack.u16 source_group=1
// B16TO32:         mov_dg unpack unpack_type=0 sdg0=0 sdg1=0 sdg2=1 sdg3=1 {{.*}}, 0x33333333
// B16TO32:         mov_dg unpack unpack_type=1 sdg0=2 sdg1=2 sdg2=3 sdg3=3 {{.*}}, 0xcccccccc
// B16TO32:         convert.bf16 all_lanes target_type=fp32
// B16TO32-NOT:     {{convert|mov_dg|mov_g}}
// B16TO32:         halt

// Of one vector, the dual group with the elements for dual group d of the
// result moves to dual group d, where one SHUFFLE spreads them. With UNPACK
// that took one to three steps more, one after the other
// (selected_kv_vector_scales: 1.13 times the cycles). Each byte of the control
// holds the number of the first byte its lane takes, for the group, and bit 7
// is set in the lane's low bytes.
// ONE16-DAG:     shr.i8 [[LANE:%V[0-9]+]], %V_LANE_ID_8, 0x1
// ONE16-DAG:     or.i32 [[CTL:%V[0-9]+]], [[LANE]], 0x8180
// ONE16-DAG:     mov_dg all sdg0=2 sdg1=2 sdg2=3 sdg3=3 weg0=3 weg1=3 weg2=3 weg3=3 [[DG:%V[0-9]+]]
// ONE16:         shuffle.u8 {{%V[0-9]+}}, [[DG]], [[CTL]]
// ONE16-NOT:     {{unpack|mov_dg|mov_g|all_lanes}}
// ONE16:         convert.bf16 target_type=fp32
// ONE16:         halt

// ONE8-DAG:      shr.i8 [[LANE:%V[0-9]+]], %V_LANE_ID_8, 0x1
// ONE8-DAG:      or.i32 [[CTL:%V[0-9]+]], [[LANE]], 0x800080
// ONE8-DAG:      mov_dg all sdg0=0 sdg1=0 sdg2=1 sdg3=1 weg0=3 weg1=3 weg2=3 weg3=3 [[DG:%V[0-9]+]]
// ONE8:          shuffle.u8 {{%V[0-9]+}}, [[DG]], [[CTL]]
// ONE8-NOT:      {{unpack|mov_dg|mov_g|all_lanes}}
// ONE8:          convert.i8 target_type=int16
// ONE8:          halt

// ONE32-DAG:     shr.{{[iu]}}8 [[LANE:%V[0-9]+]], %{{V[0-9]+|V_LANE_ID_8}}, 0x2
// ONE32-DAG:     or.i32 [[CTL:%V[0-9]+]], [[LANE]], 0x80
// ONE32-DAG:     mov_dg all sdg0=2 sdg1=2 sdg2=2 sdg3=2 weg0=3 weg1=3 weg2=3 weg3=3 [[DG:%V[0-9]+]]
// ONE32:         shuffle.u8 {{%V[0-9]+}}, [[DG]], [[CTL]]
// ONE32-NOT:     {{unpack|mov_dg|mov_g|convert}}
// ONE32:         halt
