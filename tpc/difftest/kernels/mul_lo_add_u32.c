// The sum of the low words of two 32x32->64 vector multiplies. The optimizer
// turns add(low(a), low(b)) into low(add(a, b)), a <128 x i32> add, which the
// TPC selector preshaper splits into <64 x i32> adds; it used to hit
// UNREACHABLE there.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  u32 64 2
// DIFFTEST: out u32 64 2

void main(tensor in, tensor out) {
  int5 c = {0, 0, 0, 0, 0};
  const uint64 a = v_u32_ld_tnsr_b(c, in);
  c[1] = 1;
  const uint64 b = v_u32_ld_tnsr_b(c, in);
  c[1] = 0;
  v_u32_st_tnsr(c, out, v_u32_mul_b(a, 3U).v1 + v_u32_mul_b(b, 5U).v1);
}
