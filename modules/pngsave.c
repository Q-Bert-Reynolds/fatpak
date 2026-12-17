// PNGSAVE: FILE > SAVE and SAVE AS (lib/pngdoc.h): the image as a PNG in its own colour type, depth and size: IHDR,
// the chunks read with it (PLTE, tRNS, text, colour space...: all but tIME, as they were) before and after the
// image data as they came, IDAT, IEND. The rows are compressed with fixed Huffman codes and matches with the row
// above, or one or two bytes or (RGB, RGBA) a pixel back (runs), their filters 0; IDAT comes in chunks of up to
// IDAT_SIZE bytes (the stream's buffer is the host's scratch WRAM). It goes to <name>.tmp beside the PNG, then the PNG is renamed
// <name>.bak, the .tmp renamed to it and the .bak removed; a save that fails leaves the PNG as it was.
// SAVE AS saves under MAP_SAVE_NAME, and from then on the image is that file. A box says how it went; with the
// menu's leave (PNGTOOL.MOD's SAVE) it returns 0 once saved, for the host to carry the choice out.
#include "lib/pngdoc.h"
#include "lib/stream.h"
#include "lib/text.h"

#define BUFFER 400 // the writes' bytes
#define IDAT_SIZE (BUFFER - 12) // an IDAT chunk's data: its length, type and CRC around it in the buffer

static ModuleStream* st;
static unsigned char *buffer, result, idat, bits, bit_count, cur[1 + 4 * PNG_MAX_SIDE], prev[1 + 4 * PNG_MAX_SIDE];
static unsigned int fill;
static GitU16 adler_a, adler_b;

static const unsigned int length_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
  35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const unsigned char length_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
  3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const unsigned int distance_base[21] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
  257, 385, 513, 769, 1025}; // (no distance is over 1025: an RGBA row and its filter byte)
static const unsigned char distance_extra[21] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9};

// --- Writing -------------------------------------------------------------------------------------

static void Flush(void) {
  if (fill && !result) {
    st->data = (const char*)buffer;
    st->count = fill;
    if (!(result = ModStream(STREAM_WRITE, st)) && st->done != fill) result = 0xFF; // the card's full
  }
  fill = 0;
}

static void Out(unsigned char b) {
  buffer[fill++] = b;
  if (fill == BUFFER) Flush();
}

static void Word(GitU32 w) {
  Out((unsigned char)(w >> 24));
  Out((unsigned char)(w >> 16));
  Out((unsigned char)(w >> 8));
  Out((unsigned char)w);
}

static void Crc(unsigned char b) { // a chunk's byte (in its CRC)
  PngCrc(b);
  Out(b);
}

static void Type(const char* type) {
  unsigned char i;
  png_crc = PNG_CRC_START;
  for (i = 0; i < 4; ++i) Crc(type[i]);
}

// the IDAT chunk in the buffer (its data from 8) written
static void IdatEnd(void) {
  GitU32 crc = ~png_crc;
  unsigned int n = fill - 8;
  buffer[0] = buffer[1] = 0;
  buffer[2] = n >> 8;
  buffer[3] = (unsigned char)n;
  Out((unsigned char)(crc >> 24));
  Out((unsigned char)(crc >> 16));
  Out((unsigned char)(crc >> 8));
  Out((unsigned char)crc);
  Flush();
  idat = 0;
}

static void Idat(unsigned char b) { // the compressed stream's next byte
  if (!idat) {
    fill = 4; // (the length's place)
    Type("IDAT");
    idat = 1;
  }
  Crc(b);
  if (fill == 8 + IDAT_SIZE) IdatEnd();
}

static void Bits(unsigned int value, unsigned char n) { // the low n bits, the first in the stream first
  while (n--) {
    bits |= (value & 1) << bit_count;
    value >>= 1;
    if (++bit_count == 8) {
      Idat(bits);
      bits = bit_count = 0;
    }
  }
}

static void Code(unsigned int code, unsigned char n) { // a Huffman code: its first bit the highest
  while (n--) Bits(code >> n, 1);
}

static void Literal(unsigned char b) {
  if (b < 144) Code(0x30 + b, 8);
  else Code(0x190 + b - 144, 9);
}

static void Match(unsigned int length, unsigned int distance) {
  unsigned char k = 28, symbol;
  while (length_base[k] > length) --k;
  symbol = k + 1; // (257 + k, less 256)
  if (symbol < 24) Code(symbol, 7);
  else Code(0xC0 + symbol - 24, 8);
  Bits(length - length_base[k], length_extra[k]);
  for (k = 20; distance_base[k] > distance; --k);
  Code(k, 5);
  Bits(distance - distance_base[k], distance_extra[k]);
}

// --- The rows ------------------------------------------------------------------------------------

static void Row(GitU32 at, unsigned char* to, unsigned int n) {
  unsigned int i;
  for (i = 0; i < n; ++i, ++at) {
    Window(s.rows_block + (unsigned int)(at >> 9));
    to[i] = WINDOW[(unsigned int)at & 511];
  }
}

static unsigned int Run(unsigned int r, unsigned int n, const unsigned char* from) { // cur from r matching from
  unsigned int k = 0;
  while (r + k < n && k < 258 && cur[r + k] == from[r + k]) ++k;
  return k;
}

static void Deflate(void) {
  unsigned int n = png.stride + 1, y, r, best, d, len, i;
  unsigned char bpp = png.bpp;
  GitU32 at = 0;
  Idat(0x78); // zlib: deflate, a 32 KiB window
  Idat(0x01);
  bits = bit_count = 0;
  Bits(1, 1); // the last block,
  Bits(1, 2); // fixed codes
  adler_a = 1;
  adler_b = 0;
  for (y = 0; y < png.height && !result; ++y, at += n) {
    Row(at, cur, n);
    cur[0] = 0; // (filter: none)
    for (r = 0; r < n; r += len) {
      best = 0;
      d = 0;
      if (y && (len = Run(r, n, prev)) > best) { best = len; d = n; }
      if (r >= 1 && (len = Run(r, n, cur - 1)) > best) { best = len; d = 1; }
      if (r >= 2 && (len = Run(r, n, cur - 2)) > best) { best = len; d = 2; }
      if (bpp > 2 && r >= bpp && (len = Run(r, n, cur - bpp)) > best) { best = len; d = bpp; } // a pixel back
      len = best >= 3 ? best : 1;
      if (len == 1) Literal(cur[r]);
      else Match(len, d);
      for (i = r; i < r + len; ++i) GitAdlerStep(adler_a, adler_b, cur[i]);
    }
    for (r = 0; r < n; ++r) prev[r] = cur[r];
  }
  Code(0, 7); // the block's end
  if (bit_count) Idat(bits);
  Idat(adler_b >> 8);
  Idat((unsigned char)adler_b);
  Idat(adler_a >> 8);
  Idat((unsigned char)adler_a);
  if (idat) IdatEnd();
}

// the chunks kept from first to end: as they were in the file
static void Chunks(unsigned char first, unsigned char end) {
  unsigned char* e;
  unsigned int at, n;
  for (; first < end; ++first) {
    e = PngAt(PNG_CHUNKS, (unsigned int)first << 2);
    at = e[0] | (unsigned int)e[1] << 8;
    n = e[2] | (unsigned int)e[3] << 8;
    while (n--) Out(*PngAt(PNG_FILE, at++));
  }
}

static void Png(void) {
  static const unsigned char signature[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
  unsigned char i;
  for (i = 0; i < 8; ++i) Out(signature[i]);
  Word(13);
  Type("IHDR");
  for (i = 0; i < 4; ++i) Crc(i < 2 ? 0 : (unsigned char)(i == 2 ? png.width >> 8 : png.width));
  for (i = 0; i < 4; ++i) Crc(i < 2 ? 0 : (unsigned char)(i == 2 ? png.height >> 8 : png.height));
  Crc(png.depth);
  Crc(png.type);
  Crc(0);
  Crc(0);
  Crc(0);
  Word(~png_crc);
  Chunks(0, s.after);
  Flush();
  Deflate();
  Chunks(s.after, s.chunks);
  Word(0);
  Type("IEND");
  Word(~png_crc);
  Flush();
}

// --- The file ------------------------------------------------------------------------------------

// dir/name and the extension (or none) into the buffer at offset; that place
static char* Path(unsigned int offset, const char* name, const char* ext) {
  char* d = PutText((char*)buffer + offset, m->dir);
  *d++ = '/';
  d = PutText(d, name);
  if (ext) d = PutText(d, ext);
  *d = 0;
  return (char*)buffer + offset;
}

static unsigned char Stream(unsigned char op) {
  unsigned char r = ModStream(op, st);
  return r;
}

// the .tmp written, then put in the PNG's place
static void Save(const char* target) {
  unsigned char closed;
  char *tmp, *bak, *png_path;
  result = 0;
  fill = 0;
  idat = 0;
  st->data = Path(0, target, ".tmp");
  if ((result = Stream(STREAM_REPLACE_OPEN))) return;
  Png();
  closed = Stream(STREAM_CLOSE);
  if (!result) result = closed;
  tmp = Path(0, target, ".tmp");
  if (result) {
    st->data = tmp;
    Stream(STREAM_UNLINK);
    return;
  }
  bak = Path(140, target, ".bak");
  png_path = Path(280, target, 0);
  st->data = bak;
  Stream(STREAM_UNLINK); // (an old one)
  st->data = png_path;
  StreamRenameTo(st, bak);
  if ((closed = Stream(STREAM_RENAME)) && closed != 4) { // (4: no PNG there yet, SAVE AS's)
    result = closed;
    return;
  }
  st->data = tmp;
  StreamRenameTo(st, png_path);
  if ((result = Stream(STREAM_RENAME))) { // the PNG back
    st->data = bak;
    StreamRenameTo(st, png_path);
    Stream(STREAM_RENAME);
    return;
  }
  st->data = bak;
  Stream(STREAM_UNLINK);
}

static void Box(unsigned int id) { // a box until a key
  ModBox(Str(id));
  while (!ModKey());
  ModHideBox();
}

unsigned char ModuleMain(MapContext* context) {
  ModuleStream* scratch;
  unsigned char as, leave;
  const char *target, *a, *b;
  char* d;
  PngBegin(context);
  as = m->state == MAP_SAVE_AS;
  m->state = MAP_RESUME;
  m->kept = 0;
  leave = m->leave; // (PNGTOOL.MOD's SAVE when leaving: gone if it saved, else kept on)
  m->leave = 0;
  if (s.magic != PNG_MAGIC) return PngView();
  ModStream(STREAM_SCRATCH, &scratch); // (the handle and data in the host's scratch: WRAM)
  st = scratch;
  buffer = (unsigned char*)(st + 1);
  target = as ? (const char*)MAP_SAVE_NAME(m) : (const char*)m->name;
  for (a = target, b = m->name; *a && *a == *b; ++a, ++b);
  if (*a == *b) as = 0; // (SAVE AS its own name: SAVE)
  ModBox(Str(S_PNG_SAVING));
  Save(target);
  ModHideBox();
  if (result) {
    Box(result == 0xFF ? S_DISK_FULL : S_SD_ERROR);
    return PngView();
  }
  if (as) for (a = target, d = (char*)m->name; (*d++ = *a++) != 0;); // from now on the image is that file
  m->dirty = 0;
  Box(S_SAVED);
  if (leave) {
    m->leave = leave;
    return 0; // (the host carries the menu's choice out)
  }
  return PngView();
}
