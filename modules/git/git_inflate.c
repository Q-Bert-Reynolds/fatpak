// Inflate (git_inflate.h): canonical Huffman codes decoded a bit at a time from per-length
// counts, which keeps the tables and code small at the cost of speed. No division or pointers
// to functions (module constraints, notes/GIT.md).
#include "git_inflate.h"

unsigned char git_inflate_error;

static GitU32 bits; // unread input bits, the next in bit 0 (up to 20: 12 left and a byte)
static unsigned char bit_count;
static GitU32 produced; // bytes out so far
static unsigned int adler_a, adler_b;

#define MAX_BITS 15
#define LITERALS 288 // literal/length codes (286 used, the fixed table has 288)
#define DISTANCES 30
// A code: how many patterns each length has, and its symbols in pattern order.
static unsigned int literal_count[MAX_BITS + 1], literal_symbol[LITERALS];
static unsigned int distance_count[MAX_BITS + 1], distance_symbol[DISTANCES];
static unsigned char lengths[LITERALS + DISTANCES];

static unsigned int Bits(unsigned char n) { // n <= 13: the next n bits, the first in bit 0
  unsigned int value;
  while (bit_count < n) {
    bits |= (GitU32)GitInByte() << bit_count;
    bit_count += 8;
  }
  value = (unsigned int)bits & ((1U << n) - 1);
  bits >>= n;
  bit_count -= n;
  return value;
}

static void Out(unsigned char byte) {
  GitOutByte(byte);
  ++produced;
  if ((adler_a += byte) >= 65521U) adler_a -= 65521U;
  if ((adler_b += adler_a) >= 65521U) adler_b -= 65521U;
}

// The code for n symbols' lengths (0: unused). Over-subscribed lengths are bad; an incomplete
// code is allowed (a single distance code is legal), its unused patterns fail in Decode.
static unsigned char Build(unsigned int* count, unsigned int* symbols, const unsigned char* length, unsigned int n) {
  unsigned int offsets[MAX_BITS + 1], symbol;
  int left = 1;
  unsigned char len;
  for (len = 0; len <= MAX_BITS; ++len) count[len] = 0;
  for (symbol = 0; symbol < n; ++symbol) ++count[length[symbol]];
  for (len = 1; len <= MAX_BITS; ++len) {
    left = (left << 1) - (int)count[len];
    if (left < 0) return 0;
  }
  offsets[1] = 0;
  for (len = 1; len < MAX_BITS; ++len) offsets[len + 1] = offsets[len] + count[len];
  for (symbol = 0; symbol < n; ++symbol)
    if (length[symbol]) symbols[offsets[length[symbol]]++] = symbol;
  return 1;
}

// The next symbol, or 0xFFFF for a pattern the code doesn't have.
static unsigned int Decode(const unsigned int* counts, const unsigned int* symbols) {
  unsigned int value = 0, first = 0, index = 0, count;
  unsigned char len;
  for (len = 1; len <= MAX_BITS; ++len) {
    value |= Bits(1);
    count = counts[len];
    if (value - first < count) return symbols[index + value - first];
    index += count;
    first = (first + count) << 1;
    value <<= 1;
  }
  return 0xFFFF;
}

static const unsigned int length_base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
  35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const unsigned char length_extra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
  3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const unsigned int distance_base[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
  257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const unsigned char distance_extra[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
  7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

// A Huffman block's symbols, to its end code.
static unsigned char Codes(void) {
  unsigned int symbol, length, distance;
  while (!git_inflate_error) {
    symbol = Decode(literal_count, literal_symbol);
    if (symbol < 256) { Out((unsigned char)symbol); continue; }
    if (symbol == 256) return GIT_INFLATE_OK;
    symbol -= 257;
    if (symbol >= 29) return GIT_INFLATE_BAD; // 0xFFFF too
    length = length_base[symbol] + Bits(length_extra[symbol]);
    symbol = Decode(distance_count, distance_symbol);
    if (symbol >= DISTANCES) return GIT_INFLATE_BAD;
    distance = distance_base[symbol] + Bits(distance_extra[symbol]);
    if (distance > produced) return GIT_INFLATE_BAD;
    while (length--) Out(GitOutBack(distance));
  }
  return git_inflate_error;
}

static unsigned char Fixed(void) {
  unsigned int symbol;
  for (symbol = 0; symbol < LITERALS; ++symbol)
    lengths[symbol] = symbol < 144 ? 8 : symbol < 256 ? 9 : symbol < 280 ? 7 : 8;
  Build(literal_count, literal_symbol, lengths, LITERALS);
  for (symbol = 0; symbol < DISTANCES; ++symbol) lengths[symbol] = 5;
  Build(distance_count, distance_symbol, lengths, DISTANCES);
  return Codes();
}

static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
static unsigned char Dynamic(void) {
  unsigned int literals, distances, codes, index, symbol;
  unsigned char length, repeat;
  literals = Bits(5) + 257;
  distances = Bits(5) + 1;
  codes = Bits(4) + 4;
  if (literals > 286) return GIT_INFLATE_BAD; // distances <= 32 by its 5 bits: checked below
  for (index = 0; index < 19; ++index) lengths[order[index]] = index < codes ? (unsigned char)Bits(3) : 0;
  if (!Build(literal_count, literal_symbol, lengths, 19)) return GIT_INFLATE_BAD; // the code lengths' own code
  for (index = 0; index < literals + distances && !git_inflate_error;) {
    symbol = Decode(literal_count, literal_symbol);
    if (symbol < 16) { lengths[index++] = (unsigned char)symbol; continue; }
    if (symbol == 16) {
      if (!index) return GIT_INFLATE_BAD;
      length = lengths[index - 1];
      repeat = 3 + (unsigned char)Bits(2);
    }
    else if (symbol == 17) { length = 0; repeat = 3 + (unsigned char)Bits(3); }
    else if (symbol == 18) { length = 0; repeat = 11 + (unsigned char)Bits(7); }
    else return GIT_INFLATE_BAD;
    if (index + repeat > literals + distances) return GIT_INFLATE_BAD;
    while (repeat--) lengths[index++] = length;
  }
  if (git_inflate_error) return git_inflate_error;
  if (distances > DISTANCES || !lengths[256]) return GIT_INFLATE_BAD; // no end code
  if (!Build(literal_count, literal_symbol, lengths, literals) || !Build(distance_count, distance_symbol, lengths + literals, distances)) return GIT_INFLATE_BAD;
  return Codes();
}

static unsigned char Stored(void) {
  unsigned int length, check;
  bits = 0; bit_count = 0; // to the byte
  length = GitInByte(); length |= (unsigned int)GitInByte() << 8;
  check = GitInByte(); check |= (unsigned int)GitInByte() << 8;
  if ((check ^ 0xFFFFU) != length) return GIT_INFLATE_BAD; // its complement, 16 bits on any int
  while (length-- && !git_inflate_error) Out(GitInByte());
  return git_inflate_error;
}

unsigned char GitInflate(GitU32* size) {
  unsigned int header;
  unsigned char last, type, result, i;
  GitU32 check = 0;
  git_inflate_error = 0;
  bits = 0; bit_count = 0;
  produced = 0;
  adler_a = 1; adler_b = 0;
  header = (unsigned int)GitInByte() << 8;
  header |= GitInByte();
  if (git_inflate_error) return git_inflate_error;
  // Deflate with a window up to 32 KiB, no preset dictionary, and the check: a multiple of 31.
  if ((header & 0x0F00) != 0x0800 || (header >> 12) > 7 || (header & 0x20)) return GIT_INFLATE_BAD;
  while (header >= 31) header -= 31;
  if (header) return GIT_INFLATE_BAD;
  do {
    last = (unsigned char)Bits(1);
    type = (unsigned char)Bits(2);
    result = type == 0 ? Stored() : type == 1 ? Fixed() : type == 2 ? Dynamic() : GIT_INFLATE_BAD;
    if (git_inflate_error) result = git_inflate_error; // missing input reads as 0 bits: say so, not BAD
    if (result) return result;
  } while (!last);
  bits = 0; bit_count = 0; // the checksum starts on a byte
  for (i = 0; i < 4; ++i) check = check << 8 | GitInByte();
  if (git_inflate_error) return git_inflate_error;
  *size = produced;
  return check == ((GitU32)adler_b << 16 | adler_a) ? GIT_INFLATE_OK : GIT_INFLATE_CHECK;
}
