// Arithmetic shifts right and `c - x`, which both compilers build from ASH by
// a negated amount and SUB with the NEG switch: vectors and scalars of 32, 16
// and 8 bits, shifted by every constant amount below the element size and by
// the same amounts at run time (a vector of amounts, and a scalar), and c - x
// for constants at the edges of each type.
//
// Row k of the shift outputs is the shift by k: constant in sh32/sh16/sh8,
// a scalar run-time amount in shs32, a vector of amounts (k + lane) % bits in
// shv32. Rows of the scalar outputs hold one scalar result each, broadcast:
// the shifts by constants, then c - x for scalars.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: in  i32 64 1 range=-2147483648,2147483647
// DIFFTEST: out i32 64 32
// DIFFTEST: out i16 128 16
// DIFFTEST: out i8 256 8
// DIFFTEST: out i32 64 32
// DIFFTEST: out i32 64 32
// DIFFTEST: out i32 64 64
// DIFFTEST: out i32 64 8
// DIFFTEST: out i16 128 8
// DIFFTEST: out i8 256 8

void main(tensor in, tensor sh32, tensor sh16, tensor sh8, tensor shs32,
          tensor shv32, tensor scalars, tensor neg32, tensor neg16,
          tensor neg8) {
  int5 c = {0, 0, 0, 0, 0};
  const int64 x = v_i32_ld_tnsr_b(c, in);
  const short128 h = (short128)x;
  const char256 b = (char256)x;
  const int xs = s_i32_ld_g((__global int *)gen_addr(c, in, 0, 0, 1, 0));

#define SH32(k) c[1] = (k); v_i32_st_tnsr(c, sh32, x >> (k));
#define SH16(k) c[1] = (k); v_i16_st_tnsr(c, sh16, h >> (k));
#define SH8(k) c[1] = (k); v_i8_st_tnsr(c, sh8, b >> (k));
#define SCALAR(r, v) c[1] = r; v_i32_st_tnsr(c, scalars, (int64)(int)(v));
#define EIGHT(M, o) M(o) M(o + 1) M(o + 2) M(o + 3) M(o + 4) M(o + 5) M(o + 6) M(o + 7)

  EIGHT(SH32, 0) EIGHT(SH32, 8) EIGHT(SH32, 16) EIGHT(SH32, 24)
  EIGHT(SH16, 0) EIGHT(SH16, 8)
  EIGHT(SH8, 0)

  // Run-time amounts: a scalar, and a vector of them.
  const int64 lane = (int64)V_LANE_ID_32;
  for (int k = 0; k < 32; ++k) {
    c[1] = k;
    v_i32_st_tnsr(c, shs32, x >> k);
    v_i32_st_tnsr(c, shv32, x >> ((lane + k) & 31));
  }

  // Scalars: by constants, rows 0..31 (i32), 32..47 (i16), 48..55 (i8).
  const short hs = (short)xs;
  const char bs = (char)xs;
#define SS32(k) SCALAR((k), xs >> (k))
#define SS16(k) SCALAR(32 + (k), (short)(hs >> (k)))
#define SS8(k) SCALAR(48 + (k), (char)(bs >> (k)))
  EIGHT(SS32, 0) EIGHT(SS32, 8) EIGHT(SS32, 16) EIGHT(SS32, 24)
  EIGHT(SS16, 0) EIGHT(SS16, 8)
  EIGHT(SS8, 0)

  // Scalar c - x, rows 56..63.
  SCALAR(56, 9 - xs) SCALAR(57, -xs) SCALAR(58, 0x7fffffff - xs)
  SCALAR(59, (int)0x80000000 - xs) SCALAR(60, (short)(7 - hs))
  SCALAR(61, (short)(-0x8000 - hs)) SCALAR(62, (char)(3 - bs))
  SCALAR(63, (char)(-0x80 - bs))

  // c - x for constants at the edges of each type, and -x.
#define NEG32(r, k) c[1] = r; v_i32_st_tnsr(c, neg32, (k) - x);
#define NEG16(r, k) c[1] = r; v_i16_st_tnsr(c, neg16, (short)(k) - h);
#define NEG8(r, k) c[1] = r; v_i8_st_tnsr(c, neg8, (char)(k) - b);
  NEG32(0, 0) NEG32(1, 7) NEG32(2, -1) NEG32(3, 0x7fffffff)
  NEG32(4, (int)0x80000000) NEG32(5, 255) NEG32(6, -256) NEG32(7, 65536)
  NEG16(0, 0) NEG16(1, 7) NEG16(2, -1) NEG16(3, 0x7fff)
  NEG16(4, -0x8000) NEG16(5, 255) NEG16(6, -256) NEG16(7, 1)
  NEG8(0, 0) NEG8(1, 7) NEG8(2, -1) NEG8(3, 0x7f)
  NEG8(4, -0x80) NEG8(5, 1) NEG8(6, -2) NEG8(7, 0x40)
}
