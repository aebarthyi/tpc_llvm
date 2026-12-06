// Habana's tpc-clang accepts -fno-reroll-loops and -freroll-loops (its LLVM 14
// still has the loop reroller; Gaudium's qsa kernels pass -fno-reroll-loops).
// The fork has no reroller: -fno-reroll-loops is accepted silently, as it asks
// for what the fork does anyway, and -freroll-loops is reported as not
// supported. Both were "unknown argument" errors before.

// RUN: %tpc_clang -march=gaudi2 -O2 -fno-reroll-loops -c %s -o /dev/null 2>&1 | FileCheck --allow-empty -check-prefix NO %s
// RUN: %tpc_clang -march=gaudi2 -O2 -freroll-loops -c %s -o /dev/null 2>&1 | FileCheck -check-prefix YES %s

// NO-NOT: {{.}}
// YES: warning: optimization flag '-freroll-loops' is not supported

void main(tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  v_f32_st_tnsr(c, out, 1.0f);
}
