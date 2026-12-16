#ifndef FATPAK_MODULE_MAPSYM_H
#define FATPAK_MODULE_MAPSYM_H
// The map editor's numbered records (notes/MAP_EDITOR.md, milestone 7): a door, text or script number is its
// record's place among the document's lines of that kind (lib/mapdoc.h). MAPTOOL.MOD's panel steps through
// them by name.
#include "mapdoc.h"

extern unsigned char map_sym_count; // MapNth's: how many lines of the kind there are

// the line of the kth record of kind (K_TEXT, K_DOOR, K_SCRIPT...), NO_STRING if there's none; map_sym_count
unsigned int MapNth(unsigned char kind, unsigned char k);
#endif
