// PNGSAVE: FILE > SAVE and SAVE AS (lib/pngdoc.h, lib/pngfile.c: the .tmp, .bak and boxes) of a PNG, in its own
// colour type, depth and size: IHDR, the chunks read with it (PLTE, tRNS, text, colour space...: all but tIME, as
// they were) before and after the image data as they came, IDAT, IEND. The rows are compressed with fixed
// Huffman codes and matches with the row above, or one or two bytes or (RGB, RGBA) a pixel back (runs), their
// filters 0; IDAT comes in chunks of up to IDAT_SIZE bytes. A GIF goes to GIFSAVE.MOD.
#include "lib/pngdoc.h"
#include "lib/pngfile.h"

#define IDAT_SIZE (SAVE_BUFFER - 12) // an IDAT chunk's data: its length, type and CRC around it in the save_buffer

static unsigned char idat, bits, bit_count, cur[1 + 4 * PNG_MAX_SIDE], prev[1 + 4 * PNG_MAX_SIDE];
static GitU16 adler_a, adler_b;

static const unsigned int length_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
  35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const unsigned char length_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
  3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const unsigned int distance_base[21] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
  257, 385, 513, 769, 1025}; // (no distance is over 1025: an RGBA row and its filter byte)
static const unsigned char distance_extra[21] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9};

// --- Writing -------------------------------------------------------------------------------------

static void Word(GitU32 w) {
  SaveOut((unsigned char)(w >> 24));
  SaveOut((unsigned char)(w >> 16));
  SaveOut((unsigned char)(w >> 8));
  SaveOut((unsigned char)w);
}

static void Crc(unsigned char b) { // a chunk's byte (in its CRC)
  PngCrc(b);
  SaveOut(b);
}

static void Type(const char* type) {
  unsigned char i;
  png_crc = PNG_CRC_START;
  for (i = 0; i < 4; ++i) Crc(type[i]);
}

// the IDAT chunk in the save_buffer (its data from 8) written
static void IdatEnd(void) {
  GitU32 crc = ~png_crc;
  unsigned int n = save_fill - 8;
  save_buffer[0] = save_buffer[1] = 0;
  save_buffer[2] = n >> 8;
  save_buffer[3] = (unsigned char)n;
  SaveOut((unsigned char)(crc >> 24));
  SaveOut((unsigned char)(crc >> 16));
  SaveOut((unsigned char)(crc >> 8));
  SaveOut((unsigned char)crc);
  SaveFlush();
  idat = 0;
}

static void Idat(unsigned char b) { // the compressed stream's next byte
  if (!idat) {
    save_fill = 4; // (the length's place)
    Type("IDAT");
    idat = 1;
  }
  Crc(b);
  if (save_fill == 8 + IDAT_SIZE) IdatEnd();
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
  for (y = 0; y < png.height && !save_result; ++y, at += n) {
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
    while (n--) SaveOut(*PngAt(PNG_FILE, at++));
  }
}

void PngWrite(void) {
  static const unsigned char signature[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
  unsigned char i;
  idat = 0;
  for (i = 0; i < 8; ++i) SaveOut(signature[i]);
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
  SaveFlush();
  Deflate();
  Chunks(s.after, s.chunks);
  Word(0);
  Type("IEND");
  Word(~png_crc);
  SaveFlush();
}

unsigned char ModuleMain(MapContext* context) { return PngSaveMain(context, MAP_GIF_SAVE); } // (a GIF: GIFSAVE.MOD)
