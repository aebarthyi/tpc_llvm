// Inner loops that the modulo scheduler pipelines, running 0 to 15 times: row y
// runs them y times. They scatter rows by an index list, gather with a value
// that is used after the loop, count from a start other than 0 and count down.
// The check for no iterations, the one for the pipelined loop and the one after
// it are merged, so every trip count takes its way through them.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  i32 64 32
// DIFFTEST: out i32 64 32 16
// DIFFTEST: out i32 64 32 16
// DIFFTEST: out i32 64 4 16
// DIFFTEST: index-space 1 16
// DIFFTEST: scalar i32 5

void main(tensor in, tensor scattered, tensor gathered, tensor last, int k) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  int list[32];
#pragma loop_unroll(1)
  for (int j = 0; j < 32; j++) list[j] = (j * 7 + k) & 31;
  for (int y = start[1]; y < end[1]; y++) {
    int5 c = {0, y, 0, 0, 0}, o = {0, 0, y, 0, 0}, l = {0, 0, y, 0, 0};
    int64 v = v_i32_ld_tnsr_b(c, in);
    for (int j = 0; j < 32; j++) {
      o[1] = j;
      v_i32_st_tnsr(o, scattered, 0);
      v_i32_st_tnsr(o, gathered, 0);
    }

    for (int j = 0; j < y; j++) {
      o[1] = list[j];
      v_i32_st_tnsr(o, scattered, v);
    }

    // The last row gathered is used after the loop, or v when there is none.
    int64 w = v;
    for (int j = 0; j < y; j++) {
      c[1] = list[j];
      w = v_i32_ld_tnsr_b(c, in);
      o[1] = j;
      v_i32_st_tnsr(o, gathered, w ^ v);
    }
    v_i32_st_tnsr(l, last, w);

    // From a start that is not 0, with the counter used after the loop.
    int at = k;
    for (; at < y; at++) {
      o[1] = list[at] ^ 16;
      v_i32_st_tnsr(o, scattered, w);
    }
    l[1] = 1;
    v_i32_st_tnsr(l, last, at);

    // Down to 0, and one that stops at a list entry.
    for (int j = y; j > 0; j--) {
      c[1] = list[j] ^ 1;
      o[1] = 16 + j - 1;
      v_i32_st_tnsr(o, gathered, v_i32_ld_tnsr_b(c, in) + w);
    }
    // What follows a loop only when it ran.
    int ran = -1;
    if (y > 0) {
      int j = 0;
      do {
        o[1] = list[j] ^ 8;
        v_i32_st_tnsr(o, scattered, v - w);
      } while (++j < y);
      ran = s_i32_ld_g(gen_addr((int5){y, y, 0, 0, 0}, in)) + j;
    }
    int sum = 0;
    for (int j = 0; j < list[y & 3]; j++) {
      o[1] = 31 - list[j];
      sum = list[j] + y;
      v_i32_st_tnsr(o, scattered, v + sum);
    }
    l[1] = 2;
    v_i32_st_tnsr(l, last, sum);
    l[1] = 3;
    v_i32_st_tnsr(l, last, v + ran);
  }
}
