// GIFSAVE: FILE > SAVE and SAVE AS of a GIF (lib/pngdoc.h, lib/pngfile.c: the .tmp, .bak and boxes), which
// PNGSAVE.MOD hands on: the file as it was read (its header, palette, extensions: delays, transparency, looping,
// comments) with each frame's image data made again from its rows, LZW-compressed (lib/gifread.c read it).
#include "lib/pngdoc.h"
#include "lib/pngfile.h"

#define X_CHILD PNG_SCRATCH          // a code's first longer code (2 bytes each, 0: none; 16 blocks)
#define X_SIBLING (PNG_SCRATCH + 16) // the next code with the same prefix (16 blocks)
#define X_CHAR (PNG_SCRATCH + 32)    // a code's last character (8 blocks)

static unsigned char sub[255], sub_n, bit_n; // the data sub-block being filled; the bits in acc
static GitU32 acc;
static unsigned int pixel_block, pixel_off; // the next pixel in the frame's rows

static unsigned int Get(unsigned int block, unsigned int code) {
  unsigned char* p = PngAt(block, code << 1);
  return p[0] | (unsigned int)p[1] << 8;
}

static void Set(unsigned int block, unsigned int code, unsigned int v) {
  unsigned char* p = PngAt(block, code << 1);
  p[0] = (unsigned char)v;
  p[1] = v >> 8;
}

static void Byte(unsigned char b) { // the image data's next byte, in sub-blocks of up to 255
  unsigned char i;
  sub[sub_n++] = b;
  if (sub_n == 255) {
    SaveOut(255);
    for (i = 0; i < 255; ++i) SaveOut(sub[i]);
    sub_n = 0;
  }
}

static void Put(unsigned int code, unsigned char size) { // its bits, the lowest first
  acc |= (GitU32)code << bit_n;
  for (bit_n += size; bit_n >= 8; bit_n -= 8) {
    Byte((unsigned char)acc);
    acc >>= 8;
  }
}

static unsigned char Pixel(void) { // the frame's next pixel (past each row's filter byte)
  unsigned char v;
  if (pixel_off == 512) {
    pixel_off = 0;
    ++pixel_block;
  }
  Window(pixel_block);
  v = WINDOW[pixel_off++];
  return v;
}

static void Encode(unsigned char mcs) {
  unsigned int clear = 1 << mcs, next = 0, prefix = 0, k, x, y, i;
  unsigned char size = 0, c, fresh = 1;
  sub_n = bit_n = 0;
  acc = 0;
  pixel_block = s.rows_block;
  pixel_off = 0;
  for (y = 0; y < png.height; ++y)
    for (x = 0; x < png.width; ++x) {
      if (!x) Pixel(); // (its filter byte)
      c = Pixel();
      if (!x && !y) { // a clear code first
        for (i = 0; i < clear; ++i) Set(X_CHILD, i, 0);
        next = clear + 2;
        size = mcs + 1;
        Put(clear, size);
        prefix = c;
        fresh = 1;
        continue;
      }
      for (k = Get(X_CHILD, prefix); k && *PngAt(X_CHAR, k) != c; k = Get(X_SIBLING, k));
      if (k) { // prefix + c is a code: longer
        prefix = k;
        continue;
      }
      Put(prefix, size);
      fresh = 0;
      *PngAt(X_CHAR, next) = c; // prefix + c, the next code
      Set(X_CHILD, next, 0);
      Set(X_SIBLING, next, Get(X_CHILD, prefix));
      Set(X_CHILD, prefix, next);
      if (next++ == (1u << size) && size < 12) ++size; // (as a decoder will, one code behind)
      if (next == 4096) { // full: a clear code, the table again
        Put(clear, size);
        for (i = 0; i < clear; ++i) Set(X_CHILD, i, 0);
        next = clear + 2;
        size = mcs + 1;
        fresh = 1;
      }
      prefix = c;
    }
  Put(prefix, size);
  if (!fresh && next == (1u << size) && size < 12) ++size; // (the decoder's entry for it)
  Put(clear + 1, size); // the end
  if (bit_n) Byte((unsigned char)acc);
  if (sub_n) {
    SaveOut(sub_n);
    for (c = 0; c < sub_n; ++c) SaveOut(sub[c]);
  }
  SaveOut(0); // the blocks' terminator
}

void PngWrite(void) {
  unsigned int at = 0, start, end;
  unsigned char k, mcs, bits, *e;
  for (bits = 1; (1u << bits) < png.palette; ++bits); // (each index has to be a literal code)
  if (bits < 2) bits = 2;
  for (k = 0;; ++k) {
    e = PngAt(PNG_CHUNKS, (unsigned int)k << 2);
    start = e[0] | (unsigned int)e[1] << 8;
    end = e[2] | (unsigned int)e[3] << 8;
    for (; at < start; ++at) SaveOut(*PngAt(PNG_FILE, at)); // (up to the frame's code size, or the file's end)
    if (k == s.frames) break;
    mcs = *PngAt(PNG_FILE, start);
    if (mcs < bits) mcs = bits;
    SaveOut(mcs);
    s.rows_block = PNG_ROWS + PngTimes(k, s.frame_blocks);
    Encode(mcs);
    at = end;
  }
  s.rows_block = PNG_ROWS + PngTimes(s.frame, s.frame_blocks);
}

unsigned char ModuleMain(MapContext* context) { return PngSaveMain(context, 0); }
