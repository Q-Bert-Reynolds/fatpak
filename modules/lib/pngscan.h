#ifndef FATPAK_MODULE_PNGSCAN_H
#define FATPAK_MODULE_PNGSCAN_H
// The PNG editor's cells from its rows (pngdoc.h): each different tile once (PNG_TILES), the cells' tile numbers
// (PNG_MAP) and palettes (PNG_ATTR). PNGLOAD.MOD's, and GIFPLAY.MOD's (all a GIF's frames' tiles together, and the
// frame it stops on).
#include "pngdoc.h"

// the module's: a row of cells' tiles (512 bytes) and a row's bytes (png.stride: up to 1024)
extern unsigned char* png_band;
extern unsigned char* png_row;
extern unsigned char png_seen; // greys found, a bit a shade (PngCells sets s.greys from them; 0 first)

// n bytes at the rows' offset at (from s.rows_block) into buffer, or (write) back
void PngRowCopy(GitU32 at, unsigned char* buffer, unsigned int n, unsigned char write);
// where PngCells puts the tiles and the cells' tile numbers (from png_map_at): PNG_TILES, PNG_MAP and 0 for the
// editor's (s.tiles from 0, the palettes in PNG_ATTR); another map (GIFPLAY's: each frame's after the last) adds
// to s.tiles as it is and has no palettes
extern unsigned int png_tiles_block, png_map_block, png_map_at;
// the tiles of every cell, a row of cells at a time; 0 if there are over 256
unsigned char PngCells(void);
#endif
