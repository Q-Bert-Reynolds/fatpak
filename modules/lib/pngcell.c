// The PNG editor's pixels and cells (pngdoc.h): the views', PNGTOOL.MOD's and PNGEXP.MOD's (their tiles and undo: pngundo.c).
#include "pngdoc.h"

// --- Pixels --------------------------------------------------------------------------------------

static GitU32 RowAt(unsigned char y) { // row y's first pixel byte, from PNG_ROWS (past its filter byte)
  GitU32 at = 1, w = (GitU32)png.stride + 1;
  for (; y; y >>= 1, w <<= 1) if (y & 1) at += w;
  return at;
}

static unsigned char* Byte(GitU32 at) {
  Window(PNG_ROWS + (unsigned int)(at >> 9));
  return WINDOW + ((unsigned int)at & 511);
}

unsigned int PngPaint(unsigned int old, unsigned char palette, unsigned char color) {
  unsigned char shade = 3 - color;
  if (png.type != PNG_INDEXED) return s.greys[shade] | (old & 0xFF00); // (the alpha as it was)
  if (((unsigned int)palette << 2 | shade) >= png.palette) palette = 0;
  return palette << 2 | shade;
}

// a cell's row is depth x channels bytes (8 pixels): copied out, its pixels unpacked (in: packed, copied back)
void PngCell(unsigned char cx, unsigned char cy, unsigned int* pixels, unsigned char write) {
  unsigned char bytes[16], i, j, k, n, log, per = png.per, depth = png.depth, v;
  GitU32 at;
  for (log = 0; (1 << log) != depth; ++log);
  log += png.bpp - 1; // n = 1 << log
  n = 1 << log;
  for (j = 0; j < 8; ++j, pixels += 8) {
    at = RowAt((cy << 3) + j) + ((unsigned int)cx << log);
    if (!write) {
      for (k = 0; k < n; ++k) bytes[k] = *Byte(at + k);
      for (i = 0; i < 8; ++i) pixels[i] = PngSample(bytes, i) | (png.bpp == 2 ? (unsigned int)bytes[(i << 1) + 1] << 8 : 0);
      continue;
    }
    for (k = 0; k < n; ++k) bytes[k] = 0;
    for (i = 0; i < 8; ++i) {
      v = (unsigned char)pixels[i];
      if (!per) { // 8 bits
        bytes[i << (png.bpp - 1)] = v;
        if (png.bpp == 2) bytes[(i << 1) + 1] = pixels[i] >> 8;
        continue;
      }
      if (png.type != PNG_INDEXED) v >>= 8 - depth; // the grey back to its bits
      k = (1 << per) - 1; // the byte's last pixel
      bytes[i >> per] |= (v & ((1 << depth) - 1)) << ((k - (i & k)) << (3 - per));
    }
    for (k = 0; k < n; ++k) *Byte(at + k) = bytes[k];
  }
}

unsigned char PngPalette(const unsigned int* pixels) {
  unsigned char count[8], i, best = 0;
  if (png.type != PNG_INDEXED) return 0;
  for (i = 0; i < 8; ++i) count[i] = 0;
  for (i = 0; i < 64; ++i) ++count[(pixels[i] >> 2) & 7];
  for (i = 1; i < 8; ++i) if (count[i] > count[best]) best = i;
  return best;
}

void PngTile(const unsigned int* pixels, unsigned char* tile) {
  unsigned char i, j, colour, lo, hi, v;
  for (j = 0; j < 8; ++j) {
    for (i = lo = hi = 0; i < 8; ++i) {
      v = (unsigned char)*pixels++;
      colour = 3 - PngShade(v);
      lo = lo << 1 | (colour & 1);
      hi = hi << 1 | colour >> 1;
    }
    *tile++ = lo;
    *tile++ = hi;
  }
}
