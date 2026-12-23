# TPC fork tooling

Downstream-only tooling for maintaining this TPC fork of LLVM. Nothing in this
directory exists upstream, so upstream merges never touch it, and it is not part
of the LLVM CMake build.

## Differential tests (`difftest/`)

`difftest/run.py` checks the fork compiler for functional correctness against
Habana's closed-source `tpc-clang`. It compiles every kernel in
`difftest/kernels/` with both compilers, runs the objects on the TPC simulator
with identical, fixed-seed inputs, and compares the output tensors bit for bit.

### Setup

It needs an extracted `habanalabs-tools` package (closed compiler + simulator),
located through `TPC_HOME`:

```sh
source ~/tpc-1.24.2/env.sh        # sets TPC_HOME, PATH, LD_LIBRARY_PATH
```

The habanatools headers and libraries are Intel-confidential; they are used in
place and must never be copied into this repository. `run.py` builds its small
simulator driver (`sim_runner.cpp`) against them on first use.

### Running

```sh
# Candidate = build/bin/tpc-clang by default.
tpc/difftest/run.py

# During the upstream port: compare a new build against the last good one, so
# pre-existing differences from Habana's compiler are not reported as failures.
tpc/difftest/run.py --candidate build-port/bin/tpc-clang --baseline build/bin/tpc-clang

# A/B the same compiler with different flags.
tpc/difftest/run.py --candidate-flags=-fno-unroll-loops

# Only some kernels or architectures.
tpc/difftest/run.py --arch gaudi2 tpc/difftest/kernels/add_f32.c

# Another optimization level (the default is -O2). -O0 and -O1 take different
# paths through the pipeline, so check them when changing it.
tpc/difftest/run.py --cflags=-O0

# Compile parity: does every RC99 lit-test source still compile (or still fail
# to compile) the same way Habana's compiler and the baseline do?
tpc/difftest/run.py --compile-parity --baseline build/bin/tpc-clang
```

Results, one line per kernel and architecture:

| Verdict | Meaning |
|---------|---------|
| `PASS`  | Candidate output equals the reference output. |
| `KNOWN` | Candidate differs from the reference exactly like the baseline does (a pre-existing difference), or, in compile parity, as `KNOWN_PARITY` records. |
| `FAIL`  | Anything else, including a change in the candidate's `.tpc_metadata` relative to a baseline with the same metadata version. |
| `SKIP`  | The reference compiler cannot build the kernel for that architecture. |

`run.py` exits non-zero on any `FAIL`. Work files (objects, inputs, outputs) are
kept under `build/tpc-difftest/<kernel>/<arch>/` for debugging.

### Writing a kernel

A kernel is a TPC-C file whose tensors and launch geometry are declared in
`// DIFFTEST:` comments, much like lit `RUN:` lines:

```c
// DIFFTEST: arch gaudi gaudi2             simulated archs: gaudi, gaudi2, gaudi3
// DIFFTEST: in  f32 256 6 3 range=-4,4    input tensor: dtype, dims (dim 0 first), value range
// DIFFTEST: out f32 256 6 3               output tensor
// DIFFTEST: index-space 4 6 3             index-space geometry (missing dims = 1)
// DIFFTEST: scalar f32 0.5                scalar kernel parameter (f32, i32, u32), in order
// DIFFTEST: tolerance ulp 2               optional: allow small float differences
// DIFFTEST: cflags -O1                    optional: extra flags for every compiler
```

As with the graph compiler, inputs come before outputs: list all `in` lines
before any `out` line, in the same order as the kernel's `tensor` parameters.
Data types: `f32 bf16 f16 i32 u32 i16 u16 i8 u8 f8_152 f8_143`. Unwritten
output elements keep the fill byte `0xCD`.

Keep each kernel focused on one feature, so a failure points at a cause.

Habana's compiler is the reference for all behaviour, including where it differs
from C. For example, with a non-constant divisor both compilers take the absolute
value with `abs.i32`, which saturates, so `INT_MIN % 3` gives -1 rather than the
-2 that C expects. `abs_i32`, `sdiv_vec_edge_i32` and `srem_vec_edge_i32` cover
such inputs.

### Known issues

* **Old baselines.** Fork compilers older than the version 20 `.tpc_metadata`
  change write version 12, which current habanatools cannot run: the missing
  `irf32Mode` makes the simulator assume irf44 mode. `run.py` runs such a baseline
  with the reference object's metadata section, and does not compare its metadata
  with the candidate's.
* **Metadata the fork does not compute.** `targetSpecific`, `regIDUsed`,
  `duplicateTensors`, `exclusiveSwitch` and `unsetSmallVLM` stay 0, and
  `hashedISA` does not match Habana's values. The simulator accepts this, but
  nothing has checked it against the graph compiler or hardware.
* **Unsigned vector `/` and `%` with an operand of 2^31 or more.** Both compilers
  take the absolute value of the operands with `abs.i32`, as they do for signed
  values, so these operands act as negative numbers and the results differ from C.
  Scalar unsigned `/` and `%` are correct. `udiv_vec_u32` and `urem_vec_u32` record
  Habana's behaviour.
* **A `long` shifted by a variable amount of 0.** Habana's compiler moves the
  bits that cross between the 32-bit halves with a shift by 32 minus the
  amount, and the hardware does not shift a register by 32, so `x << n`,
  `x >> n` with `n == 0` get the other half's bits ored in (`x << 0` has the
  high word `x.hi | x.lo`). The fork gives C's result. `long_ops_i64` uses no
  zero amount; `llvm/test/CodeGen/TPC/split-i64.ll` checks the fork's code.
* **`s_u64_div` with a quotient of 2^41 or more.** Habana's library divides
  with a float reciprocal and two corrections, which run out of precision:
  `2^63 / 1` gives `0x7fffffffffe00001`. The fork's division is exact (and
  gives Habana's results for a divisor of 0). `int64_div` keeps its quotients
  below 2^40.
* **`v_u64_sub_b` with the predicate off.** Habana's library predicates only
  the subtraction of the words, not that of the borrow, so it returns the
  income minus the borrow of `a - b`. The fork returns the income.
  `int64_vec_arith` subtracts 0 there.
* **`v_u64_shl_vb` and `v_u64_shr_vb` by 0.** As for a scalar `long`, the
  bits that cross between the words are shifted by 32 minus the amount, so
  Habana's library ors the low word into the high word (left) or the high word
  into the low word (right). The fork returns `a`. `int64_vec_shift` uses
  amounts of 1 to 63.
* **`s_i64_ld_g` at `-O0`.** Habana's compiler loads the low word with
  `ld_g inc_1 l0cs`, so the high word comes from 1 byte after the low word;
  its `-O2` code steps 4 bytes, as the fork does at every level. `ld_st_g_64`
  always runs at `-O2`.
* **An `int5` indexed by a variable at `-O0`.** Habana's compiler keeps the
  coordinates in local memory and stores the first lane over the slot of the
  index, so `c[d]` reads or writes the wrong lane. The fork selects the lane
  in registers. `int5_variable_index` always runs at `-O2`, where Habana's code
  is right for the loop form; its backend cannot select a direct `c[d] = x`.
* **The carry read by an ADD with `SW_CARRY`.** Every integer ADD writes the
  carry, and Habana's scheduler moves adds across an ADD that reads it, so the
  carry can come from another add than the one before it in the source. The
  fork keeps the order. `carry_gen_u32` reads the carry only through
  `v_u32_carry_gen_b`.
* **`ll32` and `ull32` in memory.** Habana's compiler crashes on a vector of
  32 longs in local memory, which every vector function of `tpc-int64.h` has
  at `-O0`, and on some combinations at `-O2`. The `int64_vec_*` kernels keep
  their values in `uint64` variables and are SKIPped at `-O0`; the fork's `-O0`
  code of each function was checked against its `-O2` code.
* **`gaudi3`.** The fork's name for it is `doron1`, and it accepts both. The
  kernels run as `gaudi3`; compile parity builds the sources whose RUN lines name
  `doron1` or `gaudi3` with `-march=gaudi3`, since Habana's compiler has no
  `doron1`. The LLVM 12 baseline cannot build `gaudi3`, so differences from
  Habana that predate the fork's `gaudi3` support are listed in `KNOWN_PARITY`
  in `run.py`. Habana's compiler uses V40-V47 as ordinary vector registers on
  `gaudi3`; the fork does not yet.

## Microbenchmarks (`bench/`)

`bench/bench.py` times kernels on a Gaudi card; the performance figures in the
top-level `README.md` come from it. It is separate from the differential tests:
those check outputs on small inputs, while the benchmarks run larger inputs
through kernels picked for timing, and check outputs only so that every
comparison is between kernels that compute the same thing.

A benchmark is a TPC-C file in `bench/kernels/<category>/` whose tensors and
launch geometry are declared in `// BENCH:` lines, with the same directives as
`// DIFFTEST:` (see "Writing a kernel" above). Its leading comment says what it
measures and, for model kernels, where the operation comes from. Benchmarks are
named `<category>/<name>`, and the report gives a geometric mean per category.

| Category | Kernels |
|----------|---------|
| `general/` | Basic patterns: streaming elementwise ops, select, 8-bit lanes, conversion, reductions, scans, integer division, short loops, vector local memory. |
| `ml/` | Inference kernels, many modeled on operations of DeepSeek-V3 and Qwen inference (vLLM, DeepSeek's reference code): RMSNorm with and without the fused residual add, LayerNorm, softmax, GELU, SwiGLU, RoPE, decode attention, MoE routing, FP8 quantization, int4 dequantization, causal conv1d. Eight more are taken unchanged from Apache-2.0 inference projects (1cat-vllm-gaudi, GaudiInfer): a Gated DeltaNet state commit, WY-form recurrence and gated RMSNorm with quantization, a linear-attention prefill, a unit lower-triangular inverse, a GEMV, an inverse-CDF sampler and a merge of sorted index lists. |
| `hpc/` | Scientific workloads: 2-D and 3-D stencils, an FFT stage, an ODE integrator, Monte Carlo, N-body, Black-Scholes. |
| `misc/` | Anything else, for now graphics: Mandelbrot, ray tracing, Game of Life, a plasma effect. |
| `mx/` | The OCP microscaling formats of `tpc-mx.h` (e2m1fn, e4m3fn, e8m0fnu): casts both ways, MXFP4 and NVFP4 dequantization, MXFP4 quantization with the ceil (DeepSeek) and floor (OCP) scale rules, E4M3FN quantization with e8m0fnu scales, and an MXFP4 GEMV. Each is the analog of a kernel above in a native type (`general/cast_f32_bf16`, `ml/dequant_int4_f32`, `ml/fp8_quant_bf16`, `ml/control_gemv_f32`). The formats are types (`e4m3fn256`, `e2m1fn256`, ...) that can be stored and converted but not calculated with; `tpc-mx.h` describes them. `compat.h` gives Habana's compiler, which has neither, bytes for the types and the library's source; `formats.py` is the Python reference of the formats. |

### Running

There are three steps: build a bundle where the compilers are, run it on the
Gaudi machine, then print the results anywhere.

```sh
# 1. Compile every kernel with Habana's compiler (the reference) and the fork,
#    run both on the simulator, check the outputs are equal, write a bundle.
source ~/tpc-1.24.2/env.sh
tpc/bench/bench.py build --fork build/bin/tpc-clang --out build/tpc-bench

# 2. Copy the bundle to the Gaudi machine and time it there. The machine needs
#    python3, a C++ compiler and habanatools (/usr/lib/habanatools, or --lib).
rsync -a build/tpc-bench/ gaudi:tpc-bench/
ssh gaudi 'cd tpc-bench && setsid nohup python3 bench.py run --reps 10 > run.log 2>&1 < /dev/null &'

# 3. Copy the results back and print them; --markdown prints the README table.
rsync -a gaudi:tpc-bench/results.jsonl gaudi:tpc-bench/hw_env.json build/tpc-bench/
tpc/bench/bench.py report build/tpc-bench
```

`--variant NAME=COMPILER[@FLAGS]` (repeatable) replaces the default pair. The
first variant is the reference. For example, this times a fork change against
the build before it:

```sh
tpc/bench/bench.py build --out build/tpc-bench-unroll \
    --variant before=/path/to/old/tpc-clang --variant after=build/bin/tpc-clang
```

`run --filter REGEX` times only the benchmarks whose name matches, for example
`--filter '^ml/'`. `run` appends to `results.jsonl`, so another `run` adds
repetitions to the ones already there, and the report pools them. It prints
each run as it goes; `bench.py report` works at any point.

### What is measured

* **Simulator cycles** (`build`): the TPC simulator runs every index-space
  member on one TPC and reports total cycles. It models no memory stalls and
  no taken-jump penalty (about 7 cycles per taken `jmpr` on Gaudi2), so
  memory-bound kernels and branchy loops take longer on the card than the
  cycle count says.
* **Card time** (`run`): the Habana profiler (`HABANA_PROFILE=1`) records when
  each TPC starts and halts; a TPC starts once per launch and runs all of its
  index-space members before it halts. A kernel's card time is the sum of
  those start-to-halt times over the TPCs, in TPC-microseconds. This leaves out
  host and launch overhead, which the compiler does not control. The profiler
  counts in 20 ns ticks, quantized to 4 ticks. The report gives the
  median over repetitions, and ± is half the min-max range. Variants of a
  kernel run back to back, in an order that rotates every repetition.
* **Speedup** is reference time / variant time, so a value above 1 means the
  variant is faster. The geometric mean is over the kernels with results.
* **Validity:** every variant's simulator outputs must equal the reference's
  (bit for bit, or within the kernel's `tolerance`), and the card's outputs
  must equal the simulator's on every run. A kernel that fails either check is
  reported and left out of the speedups. A kernel that both compilers build to
  identical code shows the card's run-to-run noise.

### Safety on the card

* A kernel spec with no tensors hangs the card: the driver resets it after
  30 s. Every benchmark declares an output tensor, and `run` refuses a spec
  without tensors.
* `run` stops at the first failed or traceless run.
* A card opens in one process at a time. `run` refuses to start while another
  process holds a `/dev/accel/accelN` device (a serving job, for example), and
  never stops such processes. `--force` tries anyway.
* The card returns 0xFF in output elements a kernel does not write; the
  simulator returns 0xCD. Their outputs could not be compared, so `build`
  rejects a kernel that leaves output elements unwritten.

### Writing a benchmark

Keep each kernel to one kind of work, so a speedup points at a cause. Give it
enough work for the reference to take at least ~20000 simulator cycles, and
keep each tensor to a few MB, since the bundle is copied to the Gaudi machine.
Write every output element. Name the code paths it exercises in the leading
comment.

A kernel whose result has an exact definition can also be checked against it:
put `<name>.py` next to `<name>.c` with a function `reference(ins)` that takes
the input tensors as numpy arrays (indexed in reverse order of the `// BENCH:`
dimensions, trailing 1s dropped) and returns a list with one array per output,
or an `(array, tolerance)` pair for an absolute tolerance. Elements are
otherwise compared bit for bit, with NaN equal to NaN. An optional
`make_inputs(rng)` replaces the `// BENCH:` input generation, for inputs that
must reach particular values (rounding midpoints, specials). `build` runs the
reference on the simulator's inputs and reports each variant that differs from
it.

## Releases (`release/`)

`release/VERSION` is the release number (MAJOR.MINOR.PATCH). A release build
shows it after the TPC version: `tpc-clang --version` prints `TPC C/C++
compiler version 2.7.33 (tpc-llvm 1.2.0)`; other builds print the TPC version
only. `release/build-deb.sh` builds the packages for the Ubuntu release it
runs on, x86-64 only, since a binary needs the glibc of the release it was
built on or newer; `release/in-container.sh` runs it in a docker or podman
container of another release. Packages it needs are listed at its top.

To make a release:

1. At the commit to release, run the usual checks (lit, difftest at -O0 to
   -O3, compile parity) and compare a Release build's objects with the
   assertions build's (`port-tools/objcmp.py`), then set `release/VERSION` and
   commit.
2. On an Ubuntu 22.04 x86-64 machine, from a checkout of that commit:

   ```sh
   tpc/release/build-deb.sh            # Ubuntu 22.04 packages, in ./dist
   tpc/release/in-container.sh 24.04   # Ubuntu 24.04 packages, in ./dist
   ```

   Each builds tpc-clang and tpc-llvm-objdump (Release, assertions off, TPC
   target only), runs the TPC lit tests on that build, writes the `.deb`, the
   `.tar.gz` and their `SHA256SUMS`, and compiles and disassembles a kernel
   with the packaged compiler. It stops on an uncommitted change in the tree.
3. Check that each packaged compiler generates the code of the verified one,
   on a machine whose glibc is at least the package's:

   ```sh
   mkdir pkg && tar -C pkg -xzf dist/tpc-llvm-1.2.0-ubuntu-22.04-x86_64.tar.gz
   for o in 0 1 2 3; do
     tpc/port-tools/objcmp.py build/bin/tpc-clang pkg/tpc-llvm/bin/tpc-clang \
       -j 8 --cflags=-O$o
   done
   ```

   Every case must be `same` or `both-fail`.
4. Tag the commit `v<version>`, push the tag, create the GitHub release from
   it, and upload the two `.deb`, the two `.tar.gz` and the two `SHA256SUMS`
   files. The README's installation commands name the files of the current
   release; update them with `release/VERSION`.
