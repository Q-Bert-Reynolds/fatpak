// The PNG editor's undo and redo (pngdoc.h): PNGDO.MOD's.
#include "pngdoc.h"

static unsigned int png_other[64]; // a step's pixels

// step i's pixels and its cell's swapped; its joined flag
static unsigned char Swap(unsigned char i) {
  unsigned char k, cx, cy, joined, *e = PngStep(i);
  cx = e[0];
  cy = e[1];
  joined = e[2];
  for (k = 0; k < 64; ++k) png_other[k] = e[4 + (k << 1)] | (unsigned int)e[5 + (k << 1)] << 8;
  PngCell(cx, cy, png_cell, 0);
  e = PngStep(i);
  for (k = 0; k < 64; ++k) {
    e[4 + (k << 1)] = (unsigned char)png_cell[k];
    e[5 + (k << 1)] = png_cell[k] >> 8;
  }
  PngCell(cx, cy, png_other, 1);
  PngRefresh(cx, cy);
  return joined;
}

void PngUndo(unsigned char redo) {
  unsigned char more = 1;
  while (more && (redo ? s.redos : s.undos)) {
    if (redo) {
      Swap(s.head);
      s.head = (s.head + 1) & (PNG_UNDOS - 1);
      --s.redos;
      ++s.undos;
      more = s.redos && PngStep(s.head)[2]; // the next step's part of the same change
    }
    else {
      s.head = (s.head - 1) & (PNG_UNDOS - 1);
      more = Swap(s.head);
      --s.undos;
      ++s.redos;
    }
    m->dirty = 1;
  }
}
