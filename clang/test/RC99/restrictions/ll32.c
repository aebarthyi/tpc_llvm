// RUN: %clang_cc1 -triple tpc-none-none -std=rc99 -fsyntax-only -verify %s

// A vector of 32 longs is a vector register, as an int64 is: its elements
// cannot be accessed (this asserted before). bool32, its predicate, allows
// the operations of bool64.

void main(int src) {
  ll32 __local *p = (ll32 __local *)src;
  ll32 x = *p++;
  ull32 y = (ull32)*p;
  long e = x[2];    // expected-error{{access to elements of type 'll32' (vector of 32 'long' values) is not allowed}}
  y[0] = 1;         // expected-error{{access to elements of type 'ull32' (vector of 32 'unsigned long' values) is not allowed}}
  int64 w = (int64)x;
  x = (ll32)w;

  bool32 __local *q = (bool32 __local *)src;
  bool32 a = *q++;
  bool32 b = *q;
  bool32 r = a & b;
  r = ~r;
  r = a + b;        // expected-error{{this operation is not allowed on 'bool256', 'bool128' or 'bool64' operands}}
  r++;              // expected-error{{this operation is not allowed on 'bool256', 'bool128' or 'bool64' operands}}
  bool256 m = from_bool32(r);
  r = to_bool32(m);
}
