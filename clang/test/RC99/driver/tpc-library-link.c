// RUN: %tpc_clang -march=gaudi2 -c %s -### 2>&1 | FileCheck %s --check-prefix=GAUDI2
// RUN: %tpc_clang -march=gaudi -c %s -### 2>&1 | FileCheck %s --check-prefix=OTHER
// RUN: %tpc_clang -march=gaudi3 -c %s -### 2>&1 | FileCheck %s --check-prefix=OTHER
// RUN: %tpc_clang -march=gaudi2 -tpc-library -c %s -### 2>&1 | FileCheck %s --check-prefix=OTHER

// The driver links the TPC function library, which holds the code of the
// functions that tpc-lane.h, tpc-reduce.h, ... declare, into gaudi2 kernels,
// but not into the library itself (-tpc-library).

void main() {}

// GAUDI2: "-mlink-builtin-bitcode" "{{.*}}lib{{/|\\\\}}tpc-library-gaudi2.bc"
// OTHER-NOT: "-mlink-builtin-bitcode"
