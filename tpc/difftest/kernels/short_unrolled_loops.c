// Loops that carry a sum, unrolled in order at run time, running 0 to 15 times:
// row y runs them y times (some start or stop elsewhere). The unrolled loop and
// the one for the rest test the same counter, and one check leads to both, so
// every trip count takes its way through them. The last two count at the ends
// of the int range, where the bound of the unrolled loop must not wrap.
//
// DIFFTEST: arch gaudi2
// DIFFTEST: in  f32 1024 16
// DIFFTEST: in  i32 1024 16
// DIFFTEST: out f32 64 8 16
// DIFFTEST: out i32 64 8 16
// DIFFTEST: index-space 1 16
// DIFFTEST: scalar i32 5
// DIFFTEST: scalar i32 2147483632
// DIFFTEST: scalar i32 -2147483648

void main(tensor in, tensor ini, tensor out, tensor outi, int k, int high,
          int low) {
  const int5 start = get_index_space_offset();
  const int5 end = get_index_space_size() + start;
  for (int y = start[1]; y < end[1]; y++) {
    int5 c = {0, 0, 0, 0, 0}, o = {0, 0, y, 0, 0};

    // Step 1 from 0.
    float64 f = 1.5f;
    for (int j = 0; j < y; j++) {
      c[1] = j;
      f = f * 0.5f + v_f32_ld_tnsr_b(c, in);
    }
    v_f32_st_tnsr(o, out, f);

    // Along a row, a vector at a time, to a bound between two vectors.
    c[1] = y;
    int64 s = 7;
    for (int x = 0; x < y * 64 - 9; x += 64) {
      c[0] = x;
      s = (s ^ v_i32_ld_tnsr_b(c, ini)) + x;
    }
    v_i32_st_tnsr(o, outi, s);

    // From a start known at run time, with the counter used after the loop.
    int at = k;
    int64 t = y;
    for (; at < y; at++) {
      c[0] = 0;
      c[1] = at;
      t = t * 3 + v_i32_ld_tnsr_b(c, ini);
    }
    o[1] = 1;
    v_i32_st_tnsr(o, outi, t + at);

    // What the last iteration read, and -1 when there was none.
    int64 last = -1, u = 0;
    for (int j = 0; j < y - 2; j++) {
      c[1] = 15 - j;
      last = v_i32_ld_tnsr_b(c, ini);
      u = (u ^ last) - j;
    }
    o[1] = 2;
    v_i32_st_tnsr(o, outi, u);
    o[1] = 3;
    v_i32_st_tnsr(o, outi, last);

    // Code after the loop that only runs when the loop did.
    float64 g = 0.25f;
    if (y > 3) {
      for (int j = 3; j < y; j++) {
        c[1] = j;
        g = g * g + v_f32_ld_tnsr_b(c, in);
      }
      c[1] = 0;
      g = g - v_f32_ld_tnsr_b(c, in);
      o[1] = 2;
      v_f32_st_tnsr(o, out, g);
    }
    o[1] = 1;
    v_f32_st_tnsr(o, out, g);

    // Two copies, and scalars.
    int a = y, b = 1;
#pragma loop_unroll(2)
    for (int j = 0; j < y; j++) {
      a = a * 5 + (b ^ j);
      b = b - a;
    }
    o[1] = 4;
    v_i32_st_tnsr(o, outi, a ^ b);

    // Up to 15 below the largest int, and from the smallest.
    int64 h = 3;
    for (int j = high; j < high + y; j++) {
      c[1] = j & 15;
      h = h * 3 + v_i32_ld_tnsr_b(c, ini);
    }
    o[1] = 5;
    v_i32_st_tnsr(o, outi, h);
    int64 l = 5;
    for (int j = low; j < low + y; j++) {
      c[1] = j & 15;
      l = l * 5 + v_i32_ld_tnsr_b(c, ini);
    }
    o[1] = 6;
    v_i32_st_tnsr(o, outi, l);
    // To the smallest int: never runs.
    int64 n = 9;
    for (int j = 0; j < low; j++) {
      c[1] = j & 15;
      n = n * 7 + v_i32_ld_tnsr_b(c, ini);
    }
    o[1] = 7;
    v_i32_st_tnsr(o, outi, n);
  }
}
