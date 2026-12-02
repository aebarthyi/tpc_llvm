// RUN: %tpc_clang -march=gaudi2 -fsyntax-only %s
// RUN: not %tpc_clang -march=gaudi -fsyntax-only %s 2>&1 | FileCheck %s

// tpc-descriptor.h, which tpc-special.h includes: tensor-descriptor accessors and shuffle maps.
// Every function is declared on gaudi2 and on no other target yet;
// tpc/difftest checks their results against Habana's compiler.

typedef __typeof__(config_add_one_dim) t0;
typedef __typeof__(gen_addr_b) t1;
typedef __typeof__(get_tensor_base_addr_high) t2;
typedef __typeof__(get_tensor_base_addr_low) t3;
typedef __typeof__(get_tensor_config) t4;
typedef __typeof__(get_tensor_data_type) t5;
typedef __typeof__(get_tensor_dims) t6;
typedef __typeof__(get_tensor_last_dim) t7;
typedef __typeof__(get_tensor_valid_dims) t8;
typedef __typeof__(set_tensor_base_addr_high) t9;
typedef __typeof__(set_tensor_base_addr_low) t10;
typedef __typeof__(set_tensor_config) t11;
typedef __typeof__(set_tensor_last_dim) t12;
typedef __typeof__(transpose_tensor_2_dims) t13;
typedef __typeof__(cast_packed_nf4_to_bf16) t14;
typedef __typeof__(cast_packed_nf4_to_f32) t15;
typedef __typeof__(gen_shuffle_map_16bit_nolut) t16;
typedef __typeof__(gen_shuffle_map_32bit_nolut) t17;
typedef __typeof__(gen_shuffle_map_8bit_nolut) t18;
typedef __typeof__(gnrt_switch_even_and_odd_elements_dg_ptrn_16bit) t19;
typedef __typeof__(gnrt_switch_even_and_odd_elements_dg_ptrn_32bit) t20;
typedef __typeof__(get_long_dim_size) t21;
typedef __typeof__(get_long_dim_stride) t22;
typedef __typeof__(set_long_dim_size) t23;
typedef __typeof__(set_long_dim_stride) t24;

void main() {}

// CHECK: error: use of undeclared identifier 'config_add_one_dim'
