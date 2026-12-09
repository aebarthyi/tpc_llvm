// RUN: %clang_cc1 -triple=tpc -emit-llvm -std=rc99 -target-cpu gaudi2 %s -o - | FileCheck %s
// RUN: %tpc_clang -march=gaudi2 -O2 -c %s -o /dev/null

// gaudi2 builtins the fork crashed on or could not compile; Habana's compiler
// builds each, and the calls are the ones it makes.

__local__ half hs;
__local__ _Bool bs;
__local__ minifloat fs;

void main(tensor in, tensor out, half a, half b, half inc, int p, unsigned char u,
          int v) {
  int5 c = 0;
  int5 x = {v, 1, 2, 3, 4};
  int5 y = {1, v, 2, 3, 5};

  // The header declared a bf16 income: "Cannot create default argument".
  hs = s_f16_xor(a, b, 0, inc, p, 0);
  // CHECK: call half @llvm.tpc.xor.f16.f16.f16.i1(half {{.*}}, half {{.*}}, i8 11, i32 0, half {{.*}}, i1 {{.*}}, i1 false)

  // No case in the convert emitter: "Unhandled CONVERT intrinsic".
  hs = s_convert_u8_to_f16(u);
  // CHECK: call half @llvm.tpc.convert.f16.i8.i1(i8 {{.*}}, i8 5, i32 2816, half undef, i1 true, i1 false)

  // The minifloat pointer's type string was "q*3*", a scalable vector since
  // LLVM 17: "Missing vector size".
  __global minifloat *pf = (__global minifloat *)gen_addr(c, in);
  fs = s_f8_ld_g_inc(&pf);
  // CHECK: call { f8_143, ptr addrspace(3) } @llvm.tpc.ld.g.inc.f8_143.p3.i1(
  s_f8_st_g_inc(&pf, fs);
  // CHECK: call ptr addrspace(3) @llvm.tpc.st.g.inc.p3.f8_143(

  // A bool had 0 bytes: "Invalid item size". It steps by 1.
  __global _Bool *pb = (__global _Bool *)gen_addr(c, out);
  s_i1_st_g_inc(&pb, v > 3);
  // CHECK: call ptr addrspace(3) @llvm.tpc.st.g.inc.p3.i1(ptr addrspace(3) {{.*}}, i1 {{.*}}, i32 1,

  // No case in the dispatch: "cannot compile this builtin function yet".
  __global void *pv = gen_addr(c, in);
  bool256 m = v_i1_ld_g(pv);
  // CHECK: call <256 x i1> @llvm.tpc.ld.g.v256i1.i1(
  bfloat128 xb = v_bf16_ld_tnsr_b(c, in);
  xb = v_bf16_ld_g_vb(pv, 0, xb, v_bf16_cmp_grt_b(xb, 0), 0);
  // CHECK: call <128 x bfloat> @llvm.tpc.ld.g.v128bf16.v256i1(
  half128 xh = v_f16_ld_tnsr_b(c, in);
  xh = v_f16_ld_g_vb(pv, 0, xh, v_f16_cmp_grt_b(xh, 0), 0);
  // CHECK: call <128 x half> @llvm.tpc.ld.g.v128f16.v256i1(
  v_bf16_st_tnsr(c, out, xb);
  v_f16_st_tnsr(c, out, xh);
  v_i8_st_tnsr(c, out, v_i8_add_vb(0, 1, 0, 0, m, 0));

  // No emitter, and the declaration had no switches (Habana's has).
  bs = i_i32_cmp_eq(x, y, 0b11111);
  // CHECK: call i1 @llvm.tpc.cmp.eq.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 31, i8 2, i32 0, i1 undef, i1 true, i1 false)
  bs = i_i32_cmp_neq(x, y, 0b00001, 0, bs, p, 1);
  // CHECK: call i1 @llvm.tpc.cmp.neq.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 1, i8 2, i32 0, i1 {{.*}}, i1 {{.*}}, i1 true)
  bs = i_i32_cmp_less(x, y, 0b00011, 0, bs, p, 0);
  // CHECK: call i1 @llvm.tpc.cmp.less.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 3, i8 2, i32 0, i1 {{.*}}, i1 {{.*}}, i1 false)
  bs = i_i32_cmp_leq(x, y, 0b00011, 0, bs, p, 0);
  // CHECK: call i1 @llvm.tpc.cmp.leq.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 3, i8 2, i32 0, i1 {{.*}}, i1 {{.*}}, i1 false)
  bs = i_i32_cmp_grt(x, y, 0b00011, 0, bs, p, 0);
  // CHECK: call i1 @llvm.tpc.cmp.grt.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 3, i8 2, i32 0, i1 {{.*}}, i1 {{.*}}, i1 false)
  bs = i_i32_cmp_geq(x, y, 0b00011, 0, bs, p, 0);
  // CHECK: call i1 @llvm.tpc.cmp.geq.mask.v5i32.v5i32(<5 x i32> {{.*}}, <5 x i32> {{.*}}, i32 3, i8 2, i32 0, i1 {{.*}}, i1 {{.*}}, i1 false)
}
