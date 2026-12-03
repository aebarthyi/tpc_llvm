// RUN: %tpc_clang -march=gaudi2 -O2 -S %s -o %t2.s
// RUN: %python -c "import re, sys; L = [l for l in open(sys.argv[1]) if 'lookup_1c' in l]; P = sys.argv[2].split(','); F = sys.argv[3].split(','); G = {f: [(m.group(1), m.group(2)) for m in (re.search(r'lookup_1c\s+(BV8_\d(?: upper_half)?(?: part\d)?)\s+(%V\d+), %V\d+, 0x' + f + '$', l.strip()) for l in L) if m] for f in F}; sys.exit(not (len(L) == len(F) * len(P) and all([k.replace(' upper_half', '') for k, _ in g] == P and len({r for _, r in g}) == 1 for g in G.values()) and all('upper_half' in k for k, _ in G['5'])))" %t2.s BV8_0,BV8_1 3,4,5,6,7
// RUN: %tpc_clang -march=gaudi3 -O2 -S %s -o %t3.s
// RUN: %python -c "import re, sys; L = [l for l in open(sys.argv[1]) if 'lookup_1c' in l]; P = sys.argv[2].split(','); F = sys.argv[3].split(','); G = {f: [(m.group(1), m.group(2)) for m in (re.search(r'lookup_1c\s+(BV8_\d(?: upper_half)?(?: part\d)?)\s+(%V\d+), %V\d+, 0x' + f + '$', l.strip()) for l in L) if m] for f in F}; sys.exit(not (len(L) == len(F) * len(P) and all([k.replace(' upper_half', '') for k, _ in g] == P and len({r for _, r in g}) == 1 for g in G.values()) and all('upper_half' in k for k, _ in G['5'])))" %t3.s "BV8_0 part1,BV8_0 part2,BV8_1 part1,BV8_1 part2" 3,4,5,6,7
// RUN: %tpc_clang -march=greco -O2 -DNO_F8 -S %s -o %tg.s
// RUN: %python -c "import re, sys; L = [l for l in open(sys.argv[1]) if 'lookup_1c' in l]; P = sys.argv[2].split(','); F = sys.argv[3].split(','); G = {f: [(m.group(1), m.group(2)) for m in (re.search(r'lookup_1c\s+(BV8_\d(?: upper_half)?(?: part\d)?)\s+(%V\d+), %V\d+, 0x' + f + '$', l.strip()) for l in L) if m] for f in F}; sys.exit(not (len(L) == len(F) * len(P) and all([k.replace(' upper_half', '') for k, _ in g] == P and len({r for _, r in g}) == 1 for g in G.values()) and all('upper_half' in k for k, _ in G['5'])))" %tg.s BV8_0,BV8_1 3,4,5

// v_u8_/v_i8_/v_f8_/v_h8_lookup_1c, which the fork lacked. As in Habana's
// compiler, an 8-bit LOOKUP_1C is BV8_0 then BV8_1 into the same register,
// whatever data type the switches give (other switches are kept); on gaudi3
// each half is part 1 then part 2.

void main(tensor a, tensor b, tensor o0, tensor o1, tensor o2, tensor o3,
          tensor o4) {
  int5 c = 0;
  const uchar256 x = v_u8_ld_tnsr_b(c, a);
  v_u8_st_tnsr(c, o0, v_u8_lookup_1c(x, 3, 0, 0));
  v_i8_st_tnsr(c, o1, v_i8_lookup_1c(x, 4, SW_BV8_1, 0));
  v_u8_st_tnsr(c, o2, v_u8_lookup_1c(x, 5, SW_BV16 | SW_UPPER_HALF, 0));
#ifndef NO_F8
  v_f8_st_tnsr(c, o3, v_f8_lookup_1c(x, 6, SW_BV8_0, 0));
  v_h8_st_tnsr(c, o4, v_h8_lookup_1c(x, 7, 0, 0));
#endif
}
