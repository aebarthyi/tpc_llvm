// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DPARTIAL %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=ONE
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DPARTIAL_REG %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=ALL
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DSQZ %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=ONE
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DSQZ_REG %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=ALL
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DHW_REG %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=ONE
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DPLAIN %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=NONE
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DLOW %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=NONE
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DGLOBAL %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=GLOBAL
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DGLOBAL_REG %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=GLOBAL_REG
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DPREDICATE_LOAD %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=PREDICATE_LOAD
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DVECTOR_LOAD %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=VECTOR_LOAD
// RUN: %tpc_clang -O1 -S -x c -march=gaudi2 -DSHARED_REG %s -o - | FileCheck %s --check-prefix=SHARED_REG_ASM
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DSHARED_REG %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=SHARED_REG
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DLATER_BLOCK %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=LATER_BLOCK
// RUN: %tpc_clang -O1 -c -x c -march=gaudi2 -DUPDATE_ADDR %s -o %t.o && %metadata_disasm --mcpu=gaudi2 %t.o | FileCheck %s --check-prefix=UPDATE_ADDR

// The gen_addr rules are Habana's (fitted on 805 kernels): genAddrTensorMask
// and scalarLd count every ld_g/st_g of the address register in the function,
// whichever gen_addr wrote it; scalarSt counts a st_g only in the block of the
// gen_addr whose address it stores to, also after an update_addr.

void main(tensor a, tensor b, tensor out, int reg, int vpp) {
  int5 c = {0};
  float64 v = {0};
#if defined(PARTIAL)
  v_f32_st_tnsr_partial(c, out, v, 4, 0);
#elif defined(PARTIAL_REG)
  v_f32_st_tnsr_partial(c, reg, v, 4, 0);
#elif defined(SQZ)
  bool256 vp = *(bool256 __local *)vpp;
  v_f32_st_tnsr_sqz(c, out, 0, v, 0, vp, 0);
#elif defined(SQZ_REG)
  bool256 vp = *(bool256 __local *)vpp;
  v_f32_st_tnsr_sqz(c, reg, 0, v, 0, vp, 0);
#elif defined(HW_REG)
  squeeze_cntr s = 0;
  st_tnsr_s_hwr(c, out, s, 0, 1, 0);
#elif defined(PLAIN)
  v_f32_st_tnsr(c, out, v);
#elif defined(LOW)
  v_f32_st_tnsr_low(c, out, v);
#elif defined(GLOBAL)
  int __global *p = gen_addr(c, a, 0, 0, 1, 0);
  *p = 7;
  int __global *q = gen_addr(c, b, 0, 0, 1, 0);
  *p = *q;
#elif defined(GLOBAL_REG)
  int __global *p = gen_addr(c, reg, 0, 0, 1, 0);
  *p = 7;
#elif defined(PREDICATE_LOAD)
  __global void *p = gen_addr(c, a, 0, 0, 1, 0);
  v_f32_st_tnsr(c, out, v, 0, s_i1_ld_g(p), 0);
#elif defined(VECTOR_LOAD)
  __global void *p = gen_addr(c, a, 0, 0, 1, 0);
  v_f32_st_tnsr(c, out, v_f32_ld_g(p));
#elif defined(SHARED_REG)
  // The address of out depends on the loaded value, so it goes to the
  // register that held the address of a.
  int __global *p = gen_addr(c, a, 0, 0, 1, 0);
  int x = *p;
  int5 d = {x, 0, 0, 0, 0};
  int __global *q = gen_addr(d, out, 0, 0, 1, 0);
  *q = x + 1;
#elif defined(LATER_BLOCK)
  int __global *p = gen_addr(c, out, 0, 0, 1, 0);
  int x = *p;
  if (x > reg) {
#pragma unroll 1
    for (int i = 0; i < vpp; ++i)
      x = x * 3 + i;
    *p = x;
  }
#elif defined(UPDATE_ADDR)
  void __global *p = gen_addr(c, out, 0, 0, 1, 0);
  uint32_t_pair_t offset = {0x100};
  update_addr(&p, offset);
  *(int __global *)p = 7;
#endif
}

// ONE-NOT:  partialStore[0]
// ONE:      partialStore[2]: DB 1
// ONE-NOT:  partialStore

// ALL:      partialStore[0]: DB 1
// ALL:      partialStore[15]: DB 1

// NONE-NOT: partialStore

// GLOBAL:     scalarLd[1]: DB 1
// GLOBAL-NOT: scalarLd
// GLOBAL:     genAddrTensorMask[0]: DB 1
// GLOBAL-NEXT: genAddrTensorMask[1]: DB 1
// GLOBAL:     scalarSt[0]: DB 1
// GLOBAL-NOT: scalarSt

// GLOBAL_REG-NOT: genAddrTensorMask
// GLOBAL_REG:     scalarSt[0]: DB 1
// GLOBAL_REG:     scalarSt[15]: DB 1

// PREDICATE_LOAD: scalarLd[0]: DB 1
// PREDICATE_LOAD: genAddrTensorMask[0]: DB 1

// VECTOR_LOAD-NOT: scalarLd
// VECTOR_LOAD:     genAddrTensorMask[0]: DB 1

// SHARED_REG_ASM: gen_addr dt=int8 [[AD:%AD[0-9]+]], 0x0,
// SHARED_REG_ASM: ld_g {{.*}}[[AD]]
// SHARED_REG_ASM: gen_addr dt=int8 [[AD]], 0x2,
// SHARED_REG_ASM: st_g [[AD]],

// SHARED_REG:      scalarLd[0]: DB 1
// SHARED_REG-NEXT: scalarLd[2]: DB 1
// SHARED_REG:      genAddrTensorMask[0]: DB 1
// SHARED_REG-NEXT: genAddrTensorMask[2]: DB 1
// SHARED_REG-NOT:  scalarSt[0]
// SHARED_REG:      scalarSt[2]: DB 1
// SHARED_REG-NOT:  scalarSt

// LATER_BLOCK:     scalarLd[2]: DB 1
// LATER_BLOCK:     genAddrTensorMask[2]: DB 1
// LATER_BLOCK-NOT: scalarSt

// UPDATE_ADDR:     genAddrTensorMask[2]: DB 1
// UPDATE_ADDR:     scalarSt[2]: DB 1
// UPDATE_ADDR-NOT: scalarSt
