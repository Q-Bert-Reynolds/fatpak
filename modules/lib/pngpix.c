// PNG's pixels (png.h), shared by the PNG editor's modules.
#include "png.h"

PngInfo png;

unsigned char PngSample(const unsigned char* row, GitU16 x) {
  unsigned char per = png.per, depth = png.depth, last, v, b;
  if (!per) { // 8 bits: grey + alpha its grey, RGB and RGBA their red
    b = png.bpp;
    return row[b == 3 ? x + (x << 1) : x << (b >> 1)];
  }
  last = (1 << per) - 1; // the byte's last pixel
  v = row[x >> per] >> ((last - ((unsigned char)x & last)) << (3 - per)) & ((1 << depth) - 1);
  if (png.type == PNG_INDEXED) return v;
  for (b = depth; b < 8; b <<= 1) v |= v << b; // a grey under 8 bits scaled to 0-255, as PIL reads it for img2rgbds.py
  return v;
}
