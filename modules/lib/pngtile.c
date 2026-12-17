// A cell row's Game Boy tile line (png.h): its own file, as only the modules that scan the rows need it
// (PNGLOAD, PNGDO: lib/pngscan.c).
#include "png.h"

void PngTileLine(const unsigned char* row, GitU16 x, unsigned char* out) {
  unsigned char i, colour, lo = 0, hi = 0, sample;
  for (i = 0; i < 8; ++i) {
    sample = PngSample(row, x + i);
    colour = 3 - PngShade(sample);
    lo = lo << 1 | (colour & 1);
    hi = hi << 1 | colour >> 1;
  }
  out[0] = lo;
  out[1] = hi;
}
