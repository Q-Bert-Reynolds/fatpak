#ifndef FATPAK_MODULE_PNGSCAN_H
#define FATPAK_MODULE_PNGSCAN_H
// The PNG editor's cells from its rows (pngdoc.h): each different tile once (PNG_TILES), the cells' tile numbers
// (PNG_MAP) and palettes (PNG_ATTR). PNGLOAD.MOD's (for an image, and a GIF's next frame).
#include "pngdoc.h"

// the module's: a row of cells' tiles (512 bytes) and a row's bytes (png.stride: up to 1024)
extern unsigned char* png_band;
extern unsigned char* png_row;
extern unsigned char png_seen; // greys found, a bit a shade (PngCells sets s.greys from them; 0 first)

// n bytes at the rows' offset at (from s.rows_block) into buffer, or (write) back
void PngRowCopy(GitU32 at, unsigned char* buffer, unsigned int n, unsigned char write);
// the tiles of every cell, a row of cells at a time, s.tiles from 0; 0 if there are over 256
unsigned char PngCells(void);
#endif
