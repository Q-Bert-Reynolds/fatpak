// Git's formats (git_core.h). Portable C, but SHA-1's block on the device is SM83 assembly (the
// C one is far slower there); the C one is what the native tests run.
#include "git_core.h"

// SHA-1 (FIPS 180-4), its 80-word schedule rolled in 16 words.
#ifdef __SDCC
// The round's working words a, b, c, d, e then the new a (T): 32-bit little-endian, as SDCC keeps
// GitU32. f goes in e's place once e is added (e is dropped by the shift). Globals, not statics,
// so SDCC keeps them for the assembly.
GitU32 git_sha_v[6];
GitSha1* git_sha_s;
unsigned char git_sha_t, git_sha_kind, git_sha_n;
const GitU32 git_sha_k[4] = {0x5A827999UL, 0x6ED9EBA1UL, 0x8F1BBCDCUL, 0xCA62C1D6UL};
static void Sha1Block(GitSha1* s) __naked {
  (void)s;
  __asm
    ld hl, _git_sha_s
    ld a, e
    ld [hl+], a
    ld [hl], d
    ld h, d
    ld l, e                 ;// a..e = h[0..4]
    ld de, _git_sha_v
    call .copy4
    call .copy4
    call .copy4
    call .copy4
    call .copy4
    xor a, a
    ld [_git_sha_t], a
.round:
    cp a, 16                ;// w[t] = rol1(w[t+13] ^ w[t+8] ^ w[t+2] ^ w[t]), past the first 16
    jr c, .scheduled
    call .wptr
    push hl
    ld a, [_git_sha_t]
    add a, 13
    call .wptr
    pop de
    push de
    call .xor4
    ld a, [_git_sha_t]
    add a, 8
    call .wptr
    pop de
    push de
    call .xor4
    ld a, [_git_sha_t]
    add a, 2
    call .wptr
    pop de
    push de
    call .xor4
    pop hl
    call .rol1
.scheduled:
    ld hl, _git_sha_v       ;// T = rol5(a) + e + k + w[t]
    ld de, _git_sha_v + 20
    call .copy4
    ld hl, _git_sha_v + 20
    call .rol1
    call .rol1
    call .rol1
    call .rol1
    call .rol1
    ld hl, _git_sha_v + 16
    ld de, _git_sha_v + 20
    call .add4
    ld a, [_git_sha_t]
    ld b, 0
    cp a, 20
    jr c, .kind
    inc b
    cp a, 40
    jr c, .kind
    inc b
    cp a, 60
    jr c, .kind
    inc b
.kind:
    ld a, b
    ld [_git_sha_kind], a
    add a, a
    add a, a
    ld e, a
    ld d, 0
    ld hl, _git_sha_k
    add hl, de
    ld de, _git_sha_v + 20
    call .add4
    ld a, [_git_sha_t]
    call .wptr
    ld de, _git_sha_v + 20
    call .add4
    ld hl, _git_sha_v + 4   ;// e = f(b, c, d), a byte at a time
    ld a, 4
    ld [_git_sha_n], a
.fbyte:
    ld b, [hl]
    inc hl
    inc hl
    inc hl
    inc hl
    ld c, [hl]
    inc hl
    inc hl
    inc hl
    inc hl                  ;// HL: d
    ld a, [_git_sha_kind]
    or a, a
    jr z, .choose
    cp a, 2
    jr z, .majority
    ld a, [hl]              ;// parity: b ^ c ^ d
    xor a, c
    xor a, b
    jr .fstore
.choose:
    ld a, [hl]              ;// d ^ (b & (c ^ d))
    xor a, c
    and a, b
    xor a, [hl]
    jr .fstore
.majority:
    ld a, b                 ;// (b & c) | (d & (b | c))
    or a, c
    and a, [hl]
    ld e, a
    ld a, b
    and a, c
    or a, e
.fstore:
    inc hl
    inc hl
    inc hl
    inc hl
    ld [hl], a
    ld de, -11
    add hl, de
    ld a, [_git_sha_n]
    dec a
    ld [_git_sha_n], a
    jr nz, .fbyte
    ld hl, _git_sha_v + 16  ;// T += f
    ld de, _git_sha_v + 20
    call .add4
    ld hl, _git_sha_v + 15  ;// e, d, c, b = d, c, b, a
    ld de, _git_sha_v + 19
    ld b, 16
.shift:
    ld a, [hl-]
    ld [de], a
    dec de
    dec b
    jr nz, .shift
    ld hl, _git_sha_v + 8   ;// c = rol30(c)
    call .ror1
    call .ror1
    ld hl, _git_sha_v + 20  ;// a = T
    ld de, _git_sha_v
    call .copy4
    ld a, [_git_sha_t]
    inc a
    ld [_git_sha_t], a
    cp a, 80
    jp nz, .round
    ld hl, _git_sha_s       ;// h[0..4] += a..e
    ld a, [hl+]
    ld d, [hl]
    ld e, a
    ld hl, _git_sha_v
    call .add4
    call .add4
    call .add4
    call .add4
    jp .add4
.wptr:                      ;// HL = &w[A & 15]; DE clobbered
    and a, 15
    add a, a
    add a, a
    add a, 20
    ld e, a
    ld d, 0
    ld hl, _git_sha_s
    ld a, [hl+]
    ld h, [hl]
    ld l, a
    add hl, de
    ret
.copy4:                     ;// [DE] = [HL], both past it
    ld a, [hl+]
    ld [de], a
    inc de
    ld a, [hl+]
    ld [de], a
    inc de
    ld a, [hl+]
    ld [de], a
    inc de
    ld a, [hl+]
    ld [de], a
    inc de
    ret
.add4:                      ;// [DE] += [HL], both past it
    ld a, [de]
    add a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    adc a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    adc a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    adc a, [hl]
    ld [de], a
    inc hl
    inc de
    ret
.xor4:                      ;// [DE] ^= [HL]
    ld a, [de]
    xor a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    xor a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    xor a, [hl]
    ld [de], a
    inc hl
    inc de
    ld a, [de]
    xor a, [hl]
    ld [de], a
    ret
.rol1:                      ;// [HL] rotated left a bit; HL kept
    push hl
    inc hl
    inc hl
    inc hl
    ld a, [hl]
    rla                     ;// carry: bit 31
    pop hl
    push hl
    rl [hl]
    inc hl
    rl [hl]
    inc hl
    rl [hl]
    inc hl
    rl [hl]
    pop hl
    ret
.ror1:                      ;// [HL] rotated right a bit; HL kept
    ld a, [hl]
    rra                     ;// carry: bit 0
    push hl
    inc hl
    inc hl
    inc hl
    rr [hl]
    dec hl
    rr [hl]
    dec hl
    rr [hl]
    dec hl
    rr [hl]
    pop hl
    ret
  __endasm;
}
#else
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
#endif
// One byte into the block; a full block runs. The words are big-endian values kept little-endian
// (SDCC's and the PC's GitU32), so a word's first byte is its last in memory: byte n goes to n ^ 3.
static void Sha1Put(GitSha1* s, unsigned char byte) {
  ((unsigned char*)s->w)[s->used ^ 3] = byte;
  s->used++;
  if (s->used == 64) { Sha1Block(s); s->used = 0; }
}
void GitSha1Start(GitSha1* s) {
  s->h[0] = 0x67452301UL; s->h[1] = 0xEFCDAB89UL; s->h[2] = 0x98BADCFEUL;
  s->h[3] = 0x10325476UL; s->h[4] = 0xC3D2E1F0UL;
  s->bytes = 0;
  s->used = 0;
}
void GitSha1Add(GitSha1* s, const unsigned char* data, unsigned int n) {
  unsigned char* w = (unsigned char*)s->w;
  unsigned char used = s->used;
  s->bytes += n;
  while (n--) {
    w[used ^ 3] = *data++;
    used++;
    if (used == 64) { Sha1Block(s); used = 0; }
  }
  s->used = used;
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
void GitZlibStart(GitU32* adler, unsigned char* out) {
  *adler = 1;
  out[0] = 0x78; // deflate, 32 KiB window
  out[1] = 0x01; // no dictionary, the fastest level; 0x7801 is a multiple of 31
}
void GitStoredHeader(unsigned char* out, unsigned int n) {
  out[0] = 0; // not the final block, stored
  out[1] = (unsigned char)n; out[2] = (unsigned char)(n >> 8);
  out[3] = (unsigned char)~n; out[4] = (unsigned char)(~n >> 8);
}
void GitAdler(GitU32* adler, const unsigned char* data, unsigned int n) {
  GitU16 a = (GitU16)(*adler & 0xFFFF), b = (GitU16)(*adler >> 16);
  while (n--) {
    GitAdlerStep(a, b, *data);
    ++data;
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
static const char* const roles[] = {"author ", "committer ", ""};
unsigned int GitPerson(char* out, unsigned char role, const char* name, const char* email, GitU32 seconds, int tz) {
  char* end = Put(Put(Put(Put(Put(out, roles[role]), name), " <"), email), "> ");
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
