// gen_addr_b: the address of element (2 * x, y, z) of a tensor, used to
// store x + 100 * y + 10000 * z with a scalar store, on a 32-bit and a 16-bit
// tensor. The elements in between keep the simulator's fill. Half of the
// calls pass a false predicate, inverted polarity, switches and an income
// address: Habana's library ignores them, so these stores land as well.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out i32 64 3 2
// DIFFTEST: out u16 128 3 2
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 1

void main(tensor out0, tensor out1, int zero, int one) {
  __global void *other = gen_addr((int5)0, out0);
  for (int z = 0; z < 2; z++)
    for (int y = 0; y < 3; y++)
      for (int x = 0; x < 32; x++) {
        const int5 c = {x, y, z, 0, 0};
        const int v = x + 100 * y + 10000 * z;
        const bool odd = (x + y + z) & 1;
        __global int *p = odd ? gen_addr_b(c, 0, SW_DT_INT32, other, zero, one)
                              : gen_addr_b(c, 0, 0, 0, 1, 0);
        s_i32_st_g(p, v);
        if (x < 16) {
          const int5 c1 = {x * 2, y, z, 0, 0};
          __global int *q = odd ? gen_addr_b(c1, 1, 0, other, zero, 0)
                                : gen_addr_b(c1, 1, 0, 0, one, 0);
          s_i32_st_g(q, v);
        }
      }
}
