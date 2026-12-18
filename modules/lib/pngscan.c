// The PNG editor's cells from its rows (pngscan.h).
#include "pngscan.h"
#include "text.h"

unsigned char *png_band, *png_row, png_seen;
unsigned int png_tiles_block, png_map_block, png_map_at;
static unsigned char scan_hashes[256], scan_counts[32 * 8]; // each tile's hash; a cell's palettes counted, 8 a cell

void PngRowCopy(GitU32 at, unsigned char* buffer, unsigned int n, unsigned char write) {
  unsigned int off, take;
  unsigned char* p;
  while (n) {
    off = (unsigned int)at & 511;
    take = 512 - off;
    if (take > n) take = n;
    Window(s.rows_block + (unsigned int)(at >> 9));
    p = WINDOW + off;
    at += take;
    n -= take;
    if (write) while (take--) *p++ = *buffer++;
    else while (take--) *buffer++ = *p++;
  }
}

// the band's cell cx's tile: a matching one's number, else a new one's (256: too many)
static unsigned int Match(unsigned char cx) {
  unsigned char *tile = png_band + ((unsigned int)cx << 4), *p, i, h = 0;
  unsigned int t;
  for (i = 0; i < 16; ++i) h = (unsigned char)((h << 1 | h >> 7) ^ tile[i]);
  for (t = 0; t < s.tiles; ++t) {
    if (scan_hashes[t] != h) continue;
    p = PngAt(png_tiles_block, t << 4);
    for (i = 0; i < 16 && p[i] == tile[i]; ++i);
    if (i == 16) return t;
  }
  if (t == 256) return t;
  scan_hashes[t] = h;
  p = PngAt(png_tiles_block, t << 4);
  for (i = 0; i < 16; ++i) p[i] = tile[i];
  ++s.tiles;
  return t;
}

unsigned char PngCells(void) {
  unsigned char cy, cx, j, x, v, best, *c;
  unsigned int k = png_map_at, n = png.stride + 1, t, i;
  GitU32 at = 1;
  if (png_map_block == PNG_MAP) s.tiles = 0;
  for (cy = 0; cy < s.rows; ++cy) {
    ModProgress(Str(S_PNG_READING)); // (drawn after 5 seconds, then every 5)
    for (x = 0; x < 255; ++x) scan_counts[x] = 0;
    scan_counts[255] = 0;
    for (j = 0; j < 8; ++j, at += n) {
      PngRowCopy(at, png_row, png.stride, 0);
      if (png.type == PNG_GIF) // its indices as their palette reds: a grey image's
        for (i = 0; i < png.stride; ++i) png_row[i] = *PngAt(PNG_PLTE, png_row[i] + ((unsigned int)png_row[i] << 1));
      for (cx = 0; cx < s.cols; ++cx) {
        PngTileLine(png_row, (unsigned int)cx << 3, png_band + ((unsigned int)cx << 4) + (j << 1));
        for (x = 0; x < 8; ++x) {
          v = PngSample(png_row, ((unsigned int)cx << 3) + x);
          if (png.type == PNG_INDEXED) ++scan_counts[(cx << 3) + ((v >> 2) & 7)];
          else if (!(png_seen & (1 << (v >> 6)))) {
            png_seen |= 1 << (v >> 6);
            s.greys[v >> 6] = v;
          }
        }
      }
    }
    for (cx = 0; cx < s.cols; ++cx, ++k) {
      if ((t = Match(cx)) == 256) return 0;
      *PngAt(png_map_block, k) = (unsigned char)t;
      if (png_map_block != PNG_MAP) continue;
      c = scan_counts + (cx << 3);
      for (best = 0, j = 1; j < 8; ++j) if (c[j] > c[best]) best = j;
      *PngAt(PNG_ATTR, k) = best;
    }
  }
  return 1;
}
