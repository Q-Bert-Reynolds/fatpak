// The PNG editor's cells' tiles and undo steps (pngdoc.h): the views' and PNGDO.MOD's (undoing them: pngredo.c).
#include "pngdoc.h"

unsigned int png_cell[64]; // a cell's pixels

// --- Tiles ---------------------------------------------------------------------------------------

static unsigned char Same(unsigned int t, const unsigned char* tile) {
  unsigned char i, *p = PngAt(PNG_TILES, t << 4);
  for (i = 0; i < 16; ++i) if (p[i] != tile[i]) return 0;
  return 1;
}

// a tile number no cell uses (256 if there's none)
static unsigned int Unused(void) {
  unsigned char used[32], t;
  unsigned int c, n = PngTimes(s.rows, s.cols);
  for (t = 0; t < 32; ++t) used[t] = 0;
  for (c = 0; c < n; ++c) {
    t = *PngAt(PNG_MAP, c);
    used[t >> 3] |= 1 << (t & 7);
  }
  for (c = 0; c < 256; ++c) if (!(used[c >> 3] & (1 << (c & 7)))) break;
  return c;
}

unsigned char PngRefresh(unsigned char cx, unsigned char cy) {
  unsigned char tile[16], i, *p, pal, changed = 0;
  unsigned int k = PngCellIndex(cx, cy), n = PngTimes(s.rows, s.cols), c, old, users = 0;
  PngCell(cx, cy, png_cell, 0);
  PngTile(png_cell, tile);
  pal = PngPalette(png_cell);
  p = PngAt(PNG_ATTR, k);
  if (*p != pal) {
    *p = pal;
    changed = 1;
  }
  old = *PngAt(PNG_MAP, k);
  if (Same(old, tile)) return changed;
  for (c = 0; c < s.tiles; ++c) if (Same(c, tile)) break; // one that matches
  if (c == s.tiles) {
    for (c = 0; c < n; ++c) if (*PngAt(PNG_MAP, c) == old) ++users;
    if (users == 1) c = old; // its own: changed in place
    else if (s.tiles < 256) c = s.tiles++;
    else if ((c = Unused()) == 256) c = old; // (all 256 in use: the cells sharing it change too, until it's opened again)
    p = PngAt(PNG_TILES, c << 4);
    for (i = 0; i < 16; ++i) p[i] = tile[i];
  }
  *PngAt(PNG_MAP, k) = (unsigned char)c;
  return 1;
}

// --- Undo ----------------------------------------------------------------------------------------

unsigned char* PngStep(unsigned char i) { return PngAt(PNG_UNDO + (i >> 1), (i & 1) << 8); }

void PngPush(unsigned char cx, unsigned char cy, unsigned char joined) {
  unsigned char i, *e;
  PngCell(cx, cy, png_cell, 0);
  e = PngStep(s.head);
  e[0] = cx;
  e[1] = cy;
  e[2] = joined;
  for (i = 0; i < 64; ++i) {
    e[4 + (i << 1)] = (unsigned char)png_cell[i];
    e[5 + (i << 1)] = png_cell[i] >> 8;
  }
  s.head = (s.head + 1) & (PNG_UNDOS - 1);
  if (s.undos < PNG_UNDOS) ++s.undos;
  s.redos = 0;
  m->dirty = 1;
}
