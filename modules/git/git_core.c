// Git's formats (git_core.h). Portable C for now: SHA-1 is the hot loop, a candidate for asm once
// GIT.MOD's commands show what they need.
#include "git_core.h"

// SHA-1 (FIPS 180-4), its 80-word schedule rolled in 16 words.
static GitU32 Rol(GitU32 x, unsigned char n) { return (x << n) | (x >> (32 - n)); }
static void Sha1Block(GitSha1* s) {
  GitU32 a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], f, k, t;
  GitU32* w = s->w;
  unsigned char i;
  for (i = 0; i < 80; ++i) {
    if (i >= 16) {
      t = w[(i + 13) & 15] ^ w[(i + 8) & 15] ^ w[(i + 2) & 15] ^ w[i & 15];
      w[i & 15] = Rol(t, 1);
    }
    if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999UL; }
    else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1UL; }
    else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCUL; }
    else { f = b ^ c ^ d; k = 0xCA62C1D6UL; }
    t = Rol(a, 5) + f + e + k + w[i & 15];
    e = d; d = c; c = Rol(b, 30); b = a; a = t;
  }
  s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}
// One byte into the block, big-endian words; a full block runs.
static void Sha1Put(GitSha1* s, unsigned char byte) {
  GitU32* w = &s->w[s->used >> 2];
  *w = (s->used & 3 ? *w << 8 : 0) | byte;
  if (++s->used == 64) { Sha1Block(s); s->used = 0; }
}
void GitSha1Start(GitSha1* s) {
  s->h[0] = 0x67452301UL; s->h[1] = 0xEFCDAB89UL; s->h[2] = 0x98BADCFEUL;
  s->h[3] = 0x10325476UL; s->h[4] = 0xC3D2E1F0UL;
  s->bytes = 0;
  s->used = 0;
}
void GitSha1Add(GitSha1* s, const unsigned char* data, unsigned int n) {
  s->bytes += n;
  while (n--) Sha1Put(s, *data++);
}
void GitSha1End(GitSha1* s, unsigned char* id) {
  GitU32 bits = s->bytes << 3;
  unsigned char i;
  Sha1Put(s, 0x80);
  while (s->used != 56) Sha1Put(s, 0); // into another block when the length doesn't fit
  for (i = 0; i < 8; ++i) Sha1Put(s, i < 4 ? 0 : (unsigned char)(bits >> (56 - 8 * i))); // its high word is 0 under 512 MiB
  for (i = 0; i < GIT_ID_SIZE; ++i) id[i] = (unsigned char)(s->h[i >> 2] >> (24 - 8 * (i & 3)));
}

static const char hex_digits[] = "0123456789abcdef";
void GitHex(char* text, const unsigned char* id) {
  unsigned char i;
  for (i = 0; i < GIT_ID_SIZE; ++i) {
    *text++ = hex_digits[id[i] >> 4];
    *text++ = hex_digits[id[i] & 15];
  }
  *text = 0;
}
static unsigned char HexValue(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  return 0xFF;
}
unsigned char GitUnhex(unsigned char* id, const char* text) {
  unsigned char i, hi, lo;
  for (i = 0; i < GIT_ID_SIZE; ++i) {
    if ((hi = HexValue(text[2 * i])) == 0xFF || (lo = HexValue(text[2 * i + 1])) == 0xFF) return 0;
    id[i] = hi << 4 | lo;
  }
  return !text[GIT_HEX_SIZE];
}

// zlib (RFC 1950) around stored deflate blocks (RFC 1951 3.2.4): every block starts on a byte,
// so each header is whole bytes.
#define ADLER_MOD 65521U
void GitZlibStart(GitU32* adler, unsigned char* out) {
  *adler = 1;
  out[0] = 0x78; // deflate, 32 KiB window
  out[1] = 0x01; // no dictionary, the fastest level; 0x7801 is a multiple of 31
}
void GitStoredBlock(GitU32* adler, const unsigned char* data, unsigned int n, unsigned char* out) {
  unsigned int a = (unsigned int)(*adler & 0xFFFF), b = (unsigned int)(*adler >> 16);
  out[0] = 0; // not the final block, stored
  out[1] = (unsigned char)n; out[2] = (unsigned char)(n >> 8);
  out[3] = (unsigned char)~n; out[4] = (unsigned char)(~n >> 8);
  while (n--) {
    if ((a += *data++) >= ADLER_MOD) a -= ADLER_MOD;
    if ((b += a) >= ADLER_MOD) b -= ADLER_MOD;
  }
  *adler = (GitU32)b << 16 | a;
}
void GitZlibEnd(GitU32 adler, unsigned char* out) {
  unsigned char i;
  out[0] = 1; // the final block, stored, empty
  out[1] = out[2] = 0;
  out[3] = out[4] = 0xFF;
  for (i = 0; i < 4; ++i) out[5 + i] = (unsigned char)(adler >> (24 - 8 * i));
}

static char* Put(char* out, const char* text) {
  while (*text) *out++ = *text++;
  return out;
}
// No division or 32-bit multiply: modules can't link SDCC's helpers for them.
static const GitU32 tens[] = {1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL, 10000UL, 1000UL, 100UL, 10UL, 1UL};
unsigned char GitDecimal(char* out, GitU32 n) {
  unsigned char i, count = 0;
  char digit;
  for (i = 0; i < 10; ++i) {
    for (digit = '0'; n >= tens[i]; n -= tens[i]) ++digit;
    if (digit != '0' || count || i == 9) out[count++] = digit;
  }
  out[count] = 0;
  return count;
}
static const char* const type_names[] = {"blob ", "tree ", "commit ", "tag "};
unsigned char GitHeader(char* out, unsigned char type, GitU32 size) {
  char* end = Put(out, type_names[type]);
  return (unsigned char)(end - out) + GitDecimal(end, size) + 1;
}

static const char* const mode_names[] = {"100644 ", "100755 ", "40000 ", "120000 ", "160000 "};
unsigned char GitTreeEntry(char* out, unsigned char mode, const char* name) {
  char* end = Put(Put(out, mode_names[mode]), name);
  *end = 0;
  return (unsigned char)(end - out) + 1;
}
signed char GitTreeOrder(const char* a, unsigned char a_tree, const char* b, unsigned char b_tree) {
  unsigned char ca, cb;
  while (*a && *a == *b) { ++a; ++b; }
  ca = *a ? (unsigned char)*a : a_tree ? '/' : 0;
  cb = *b ? (unsigned char)*b : b_tree ? '/' : 0;
  return ca < cb ? -1 : ca > cb;
}

// 32-bit Unix time ends in 2106, so a leap year is any fourth one but 2100.
static unsigned char Leap(unsigned int year) { return !(year & 3) && year != 2100; }
static const unsigned int month_days[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
GitU32 GitUnixTime(unsigned int year, unsigned char month, unsigned char day,
    unsigned char hour, unsigned char minute, unsigned char second) {
  GitU32 days = month_days[month - 1] + day - 1 + (month > 2 && Leap(year)), hours;
  unsigned int y;
  for (y = 1970; y < year; ++y) days += 365 + Leap(y);
  hours = (days << 4) + (days << 3) + hour; // days * 24
  return (hours << 12) - (hours << 9) + (hours << 4) + ((unsigned int)minute << 6) - ((unsigned int)minute << 2) + second; // * 3600, minutes * 60
}
// Two digits of n < 100.
static char* Digits2(char* out, unsigned char n) {
  char tens_digit = '0';
  while (n >= 10) { n -= 10; ++tens_digit; }
  *out++ = tens_digit;
  *out++ = '0' + n;
  return out;
}
unsigned int GitPerson(char* out, const char* role, const char* name, const char* email, GitU32 seconds, int tz) {
  char* end = Put(Put(Put(Put(Put(Put(out, role), " "), name), " <"), email), "> ");
  end += GitDecimal(end, seconds);
  *end++ = ' ';
  *end++ = tz < 0 ? '-' : '+';
  {
    unsigned int minutes = tz < 0 ? -tz : tz;
    unsigned char hours = 0;
    while (minutes >= 60) { minutes -= 60; ++hours; }
    end = Digits2(Digits2(end, hours), (unsigned char)minutes);
  }
  *end++ = '\n';
  *end = 0;
  return (unsigned int)(end - out);
}
