// Quotients used in another block than the one that divides: the last thing a
// loop does is the division for its next iteration, and the first division
// stands before the loop. On gaudi2 scalar code can use a quotient 12 cycles
// after the division, also when a loop begins or repeats in between.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: out i32 64 64 2 4
// DIFFTEST: index-space 1 1 1 4
// DIFFTEST: scalar i32 1000003
// DIFFTEST: scalar i32 7
// DIFFTEST: scalar i32 64

void main(tensor out, unsigned a, unsigned b, int n) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int w = start[3]; w < end[3]; w++) {
    unsigned q = (a + w) / (b + w);
    for (int y = 0; y < n; y++) {
      int5 c = {0, y, 0, w, 0};
      v_u32_st_tnsr(c, out, y + q);
      q = (a + y * b) / (b + y);
    }
    for (int y = 0; y < n; y++) {
      int5 c = {0, y, 1, w, 0};
      v_u32_st_tnsr(c, out, (y * a) ^ q);
      q = (a + y * b) / (b + y);
    }
  }
}
