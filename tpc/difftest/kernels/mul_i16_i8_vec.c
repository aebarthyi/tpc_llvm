// A 16- and an 8-bit vector multiply by a constant: instcombine turns (x << 8) + x
// on a ushort128 into mul x, 257 and (u << 4) + u on a uchar256 into mul u, 17.
// MUL.I16 / MUL.I8 give 32-bit products in a register pair / quad, which have to be
// converted back to 16 / 8 bits, as Habana's compiler does (its convert saturates
// where C's multiply would wrap). At -O0 the 8-bit one crashed the fork.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u16 128
// DIFFTEST: in  u8  256
// DIFFTEST: out u16 128
// DIFFTEST: out u8  256

void main(tensor a, tensor b, tensor out16, tensor out8) {
  int5 c = 0;
  ushort128 x = v_u16_ld_tnsr_b(c, a);
  v_u16_st_tnsr(c, out16, (x << 8) + x);
  uchar256 u = v_u8_ld_tnsr_b(c, b);
  v_u8_st_tnsr(c, out8, (u << 4) + u);
}
