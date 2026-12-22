// RUN: %tpc_clang -march=gaudi2 -fsyntax-only -Xclang -verify %s
// RUN: %tpc_clang -march=gaudi2 -O0 -DVALID -c %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O2 -g -DVALID -c %s -o /dev/null
// RUN: %tpc_clang -march=gaudi2 -O1 -DVALID -S -emit-llvm -Xclang -disable-llvm-passes %s -o - | FileCheck %s

// The MX formats as types: stored, copied and converted, nothing else.

_Static_assert(sizeof(__e4m3fn) == 1 && sizeof(__e8m0fnu) == 1 && sizeof(__e2m1fn) == 1 && sizeof(__e2m1fnx2) == 1, "");
_Static_assert(sizeof(e4m3fn256) == 256 && sizeof(e2m1fn512) == 256, "");

#ifdef VALID
__local__ e4m3fn256 saved[4];
__local__ __e4m3fn one;

// Kernels had functions of these names before there were types.
static inline float e4m3fn(unsigned char code) { return (float)as_e4m3fn(code); }
static inline float e2m1fn(unsigned char code) { return (float)as_e2m1fn(code); }
static inline float e8m0fnu(unsigned char code) { return (float)as_e8m0fnu(code); }

__e4m3fn pick(__e4m3fn a, __e4m3fn b, int n) { return n ? a : b; }

// CHECK-LABEL: define {{.*}}@main(
// CHECK: call i8 @llvm.convert.to.arbitrary.fp.i8.f32(float {{.*}}, metadata !"Float8E4M3FN", metadata !"round.tonearest", i1 true)
// CHECK: call bfloat @llvm.convert.from.arbitrary.fp.bf16.i8(i8 {{.*}}, metadata !"Float8E4M3FN")
// CHECK: call i4 @llvm.convert.to.arbitrary.fp.i4.bf16(bfloat {{.*}}, metadata !"Float4E2M1FN", metadata !"round.tonearest", i1 true)
// CHECK: call float @llvm.convert.from.arbitrary.fp.f32.i4(i4 {{.*}}, metadata !"Float4E2M1FN")
// CHECK: call float @llvm.convert.from.arbitrary.fp.f32.i8(i8 {{.*}}, metadata !"Float8E8M0FNU")
void main(tensor in, tensor out, float f, int n) {
  int5 c = {0};
  __e4m3fn a = (__e4m3fn)f;
  bf16 h = (bf16)a;
  __e2m1fn q = (__e2m1fn)h;
  float g = (float)q + (float)as_e8m0fnu((unsigned char)130) + e4m3fn(n) + e2m1fn(n) + e8m0fnu(n);
  one = pick(a, as_e4m3fn((unsigned char)n), n);
  e4m3fn256 v = as_e4m3fn256(v_u8_ld_tnsr_b(c, in));
  e4m3fn256 w = (e4m3fn256)one;
  saved[n] = n ? v : w;
  v = saved[n + 1];
  c[0] = 256;
  v_u8_st_tnsr(c, out, as_uchar256(v));
  c[0] = 0;
  s_f32_st_g(gen_addr(c, out), g);
}
#else
void main(tensor in, int n, float f, half h) {
  __e4m3fn a, b;
  __e8m0fnu s;
  __e2m1fnx2 p;
  e4m3fn256 v, w;
  e8m0fnu256 sv;
  uchar256 u = 0;
  a = a + b;             // expected-error {{invalid operands to binary expression}}
  a = -a;                // expected-error {{invalid argument type}}
  n = a == b;            // expected-error {{invalid operands to binary expression}}
  if (a) n = 1;          // expected-error {{statement requires expression of scalar type}}
  a = f;                 // expected-error {{assigning to '__e4m3fn' from incompatible type 'float'}}
  a = 1;                 // expected-error {{assigning to '__e4m3fn' from incompatible type 'int'}}
  f = a;                 // expected-error {{assigning to 'float' from incompatible type '__e4m3fn'}}
  a = (__e4m3fn)n;       // expected-error {{no conversion from 'int' to '__e4m3fn'}}
  a = (__e4m3fn)h;       // expected-error {{no conversion from 'half' to '__e4m3fn'}}
  a = (__e4m3fn)s;       // expected-error {{no conversion from '__e8m0fnu' to '__e4m3fn'}}
  s = (__e8m0fnu)f;      // expected-error {{no conversion from 'float' to '__e8m0fnu'}}
  f = (float)p;          // expected-error {{no conversion from '__e2m1fnx2' to 'float'}}
  v = v + w;             // expected-error {{invalid operands to binary expression}}
  v = sv;                // expected-error {{from incompatible type 'e8m0fnu256'}}
  v = u;                 // expected-error {{from incompatible type 'uchar256'}}
  v = 0;                 // expected-error {{from incompatible type 'int'}}
  v = (e4m3fn256)1.0f;   // expected-error {{no conversion from 'float' to 'e4m3fn256'}}
}
#endif
