// get/set_tensor_base_addr_low/high. The simulator's addresses differ from
// run to run, so the output never holds an address itself. Both compilers
// treat a tensor load as reading no memory, so a load would not wait for a
// descriptor write; the coordinates of each load depend on the descriptor
// word read back after the write (they are 0) to keep it after the write.
//  - out0 rows 0-3: tensor 0 loaded at (0, 0) after its low base address is
//    moved by 0, 64, 128 and 37 elements, row 4: after the high word is
//    written back unchanged, rows 5-6: after the low word is moved back by 37
//    elements and written back again.
//  - out1 rows 0-15: round trips of four low and four high words through the
//    descriptor of tensor 1 (not accessed in between), row 17: a store to
//    row 16 while the low base address of out1 is one row higher, row 16:
//    a store after it is restored, rows 18-19: whether the high words of
//    tensors 0 and 2 are those of out0 and out1.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 64 4
// DIFFTEST: in  i16 128 3
// DIFFTEST: in  u8  256 2
// DIFFTEST: out f32 64 7
// DIFFTEST: out i32 64 20
// DIFFTEST: scalar i32 0
// DIFFTEST: scalar i32 0xffffffff
// DIFFTEST: scalar i32 0x12345678
// DIFFTEST: scalar i32 0x80000001

#define PUT(v) (o[1] = row++, v_i32_st_tnsr(o, 4, (int)(v)))
// A row of in0, loaded after the low base address of in0 became `expect`.
#define LOAD_AT(expect) \
  v_f32_ld_tnsr_b((int5){(int)(get_tensor_base_addr_low(0) - (expect)), 0, 0, 0, 0}, in0)

void main(tensor in0, tensor in1, tensor in2, tensor out0, tensor out1,
          unsigned q0, unsigned q1, unsigned q2, unsigned q3) {
  int5 c = 0, o = 0;
  int row = 0;
  const unsigned lo = get_tensor_base_addr_low(0);
  const unsigned hi = get_tensor_base_addr_high(0);
  const int shift[4] = {0, 64, 128, 37};
  for (int i = 0; i < 4; i++) {
    set_tensor_base_addr_low(0, lo + shift[i] * 4);
    c[1] = i;
    v_f32_st_tnsr(c, out0, LOAD_AT(lo + shift[i] * 4));
  }
  set_tensor_base_addr_high(0, hi);
  c[1] = 4;
  v_f32_st_tnsr(c, out0, LOAD_AT(lo + 37 * 4 + (get_tensor_base_addr_high(0) - hi)));
  set_tensor_base_addr_low(0, get_tensor_base_addr_low(0) - 37 * 4);
  c[1] = 5;
  v_f32_st_tnsr(c, out0, LOAD_AT(lo));
  set_tensor_base_addr_low(0, lo);
  c[1] = 6;
  v_f32_st_tnsr(c, out0, LOAD_AT(lo));

  const unsigned lo1 = get_tensor_base_addr_low(1);
  const unsigned hi1 = get_tensor_base_addr_high(1);
  const unsigned q[4] = {q0, q1, q2, q3};
  for (int i = 0; i < 4; i++) {
    set_tensor_base_addr_low(1, q[i]);
    set_tensor_base_addr_high(1, ~q[i]);
    PUT(get_tensor_base_addr_low(1));
    PUT(get_tensor_base_addr_high(1));
    set_tensor_base_addr_high(1, q[i] + 7);
    PUT(get_tensor_base_addr_high(1));
    PUT(get_tensor_base_addr_low(1));
  }
  set_tensor_base_addr_low(1, lo1);
  set_tensor_base_addr_high(1, hi1);

  const unsigned lo4 = get_tensor_base_addr_low(4);
  set_tensor_base_addr_low(4, lo4 + 64 * 4);
  PUT(1234);
  set_tensor_base_addr_low(4, lo4);
  row--;
  PUT(4321);
  row++;
  PUT(get_tensor_base_addr_high(0) == get_tensor_base_addr_high(3));
  PUT(get_tensor_base_addr_high(2) == get_tensor_base_addr_high(4));
}
