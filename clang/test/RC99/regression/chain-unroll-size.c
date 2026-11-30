// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DTRIPS=320 %s -o - | FileCheck --check-prefix=DIV4 %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DTRIPS=322 %s -o - | FileCheck --check-prefix=DIV2 %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DTRIPS=323 %s -o - | FileCheck --check-prefix=ONCE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DTRIPS=323 -mllvm -tpc-chain-unroll-remainder %s -o - | FileCheck --check-prefix=DIV4 %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm %s -o - | FileCheck --check-prefix=REM %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DCACHE %s -o - | FileCheck --check-prefix=ONCE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DCACHE -mllvm -tpc-chain-unroll-array-trips=0 %s -o - | FileCheck --check-prefix=REM %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DPRAGMA %s -o - | FileCheck --check-prefix=PRAGMA %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DPRAGMA -DCACHE %s -o - | FileCheck --check-prefix=ONCE %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DPRAGMA -DCACHE %s -o /dev/null 2>&1 | FileCheck --check-prefix=WARN %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -emit-llvm -DPRAGMA -DTRIPS=320 %s -o - | FileCheck --check-prefix=DIV2 %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -DPRAGMA -DTRIPS=320 %s -o /dev/null 2>&1 | FileCheck --allow-empty --check-prefix=NOWARN %s

// The loops below carry a float sum (a max with -DPRAGMA), which the backend
// unroller leaves alone; TPCTTIImpl::getUnrollingPreferences, and for a
// loop_unroll pragma TPCPragmaChainUnroll, have LLVM's unroller unroll such a
// loop in order instead. The copies are code that runs once per launch, which
// in serving is mostly fetched cold at every launch, so:
// - a known trip count is unrolled only by a count that divides it, without a
//   remainder loop: 4 copies for 320 trips, 2 for 322, none for 323 (17 x 19),
//   where -tpc-chain-unroll-remainder gives 4 copies with an exit after each;
// - a trip count known only at run time gets 4 copies and a remainder loop,
//   but not when the loop indexes a private array by its induction variable
//   that lets it run fewer than 32 times (-DCACHE: a row kept in 16 vectors,
//   as 1cat's DeepSeek kernels do);
// - a pragma loop left alone keeps its pragma, which the backend unroller
//   refuses with a warning, as Habana's compiler does.

void main(tensor a, tensor out) {
#if defined(TRIPS)
  const int n = TRIPS;
#else
  const int n = get_dim_size(a, 1);
#endif
  int5 c = 0;
  float64 sum = 0.0f;
#if defined(CACHE)
  float64 cache[16];
#endif
#if defined(PRAGMA)
  #pragma loop_unroll(2)
#endif
  for (int y = 0; y < n; y++) {
    c[1] = y;
    float64 x = v_f32_ld_tnsr_b(c, a);
#if defined(PRAGMA)
    x = v_f32_mul_b(x, x) + 1.0f;
    x = v_f32_mul_b(x, x) - 2.0f;
    x = v_f32_mul_b(x, x) + 3.0f;
    x = v_f32_mul_b(x, x) - 4.0f;
#endif
#if defined(PRAGMA)
    sum = v_f32_max_b(sum, x);
#else
    sum += x;
#endif
#if defined(CACHE)
    cache[y] = x;
#endif
  }
  c[1] = 0;
#if defined(CACHE)
  for (int y = 0; y < n; y++) {
    c[1] = y;
    v_f32_st_tnsr(c, out, cache[y] * sum);
  }
#else
  v_f32_st_tnsr(c, out, sum);
#endif
}

// DIV4-COUNT-4: call <64 x float> @llvm.tpc.ld.tnsr
// DIV4-NOT:     call <64 x float> @llvm.tpc.ld.tnsr

// DIV2-COUNT-2: call <64 x float> @llvm.tpc.ld.tnsr
// DIV2-NOT:     call <64 x float> @llvm.tpc.ld.tnsr

// ONCE:         call <64 x float> @llvm.tpc.ld.tnsr
// ONCE-NOT:     call <64 x float> @llvm.tpc.ld.tnsr

// REM-COUNT-5:  call <64 x float> @llvm.tpc.ld.tnsr
// REM-NOT:      call <64 x float> @llvm.tpc.ld.tnsr

// PRAGMA-COUNT-3: call <64 x float> @llvm.tpc.ld.tnsr
// PRAGMA-NOT:   call <64 x float> @llvm.tpc.ld.tnsr

// WARN:         warning: machine_unroll(2) is not applied to the loop
// NOWARN-NOT:   warning
