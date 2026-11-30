// The upper bits of a 32-bit word in scalar local memory: (unsigned short)(t >> 16),
// (unsigned char)(t >> 24), (unsigned char)(t >> 16), (short)((int)t >> 16), from a
// __local__ array and, at -O0, from a local variable (its stack slot is in local
// memory too). LD_L reads the aligned word whatever the low address bits, so a load
// narrowed to the word address + 2 or + 3 gives the low bits; the compiler has to
// load the word and shift, as Habana's does. Each output reads its own word, so no
// load is shared or forwarded from the stores.
//
// DIFFTEST: arch gaudi gaudi2 gaudi3
// DIFFTEST: out u16 128
// DIFFTEST: out u8 256
// DIFFTEST: out u8 256
// DIFFTEST: out i16 128
// DIFFTEST: out u16 128
// DIFFTEST: scalar i32 1
// DIFFTEST: scalar u32 2557891634

__local__ unsigned t[4];

static inline unsigned pick(int k) {
  switch (k) {
  case 0: return 0x7fffff;
  case 1: return 0x400001;
  default: return 0x3f800000;
  }
}

void main(tensor o16, tensor o8, tensor o8b, tensor os16, tensor ov16, int k, unsigned v) {
  int5 c = 0;
  for (int j = 0; j < 4; j++)
    t[j] = v;
  v_u16_st_tnsr(c, o16, (ushort128)(unsigned short)(t[k & 3] >> 16));
  v_u8_st_tnsr(c, o8, (uchar256)(unsigned char)(t[(k + 1) & 3] >> 24));
  v_u8_st_tnsr(c, o8b, (uchar256)(unsigned char)(t[(k + 2) & 3] >> 16));
  v_i16_st_tnsr(c, os16, (short128)(short)((int)t[(k + 3) & 3] >> 16));
  v_u16_st_tnsr(c, ov16, (ushort128)(unsigned short)(pick(k) >> 16));
}
