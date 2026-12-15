#ifndef FATPAK_MODULE_MAPOBJ_H
#define FATPAK_MODULE_MAPOBJ_H
// A v2 map's image (MAPIMG.MOD's, at MAP_IMG: the game's bytes, map_loader.inc's format) read the way the
// game's loader reads it: chunks, their links and their background objects. MAPVIEW.MOD's picking and
// MAPEDIT.MOD's edits (which change the image and the document together).
#include "mapdoc.h"

#define MAP_BASE 0x4000 // the map's address in the image
#define MAP_KEY_CHUNKS 14 // the image's key's: its chunk table's entries + 1 (a v1 map's cache: 0)
#define MAP_HEADER_CHUNKS 7 // the header's word: the chunk table
#define CHUNK_HEAD 7 // a chunk's bytes before its background list: tile, palette, area, N, E, S, W
#define SIDE_NORTH 3 // its neighbours' offsets
#define SIDE_EAST 4
#define SIDE_SOUTH 5
#define SIDE_WEST 6

typedef struct { unsigned char x1, y1, x2, y2; } ObjBox; // tiles [x1, x2) x [y1, y2) in its chunk

unsigned char ObjByte(unsigned int a); // the image's
unsigned int ObjWord(unsigned int a);
void ObjPut(unsigned int a, unsigned char b);
unsigned char ObjChunks(void); // the chunk table's
unsigned int ObjTable(void); // its address
unsigned int ObjChunk(unsigned char index); // a chunk's address, 0 past the table
unsigned char ObjNeighbour(unsigned char index, unsigned char side); // itself where it's not linked
unsigned char ObjSize(unsigned int a); // the background object at a's bytes (0 at the list's end)
unsigned int ObjAt(unsigned char chunk, unsigned char k); // its kth background object (or the end's 0)
unsigned char ObjCount(unsigned char chunk);
void ObjBounds(unsigned int a, ObjBox* box); // the tiles it covers (a stamp's from its size), clipped to 32
// the last object before index before (MAP_NONE: all) covering tile x, y of chunk: the one on top; MAP_NONE if none
unsigned char ObjHit(unsigned char chunk, unsigned char x, unsigned char y, unsigned char before);
#endif
