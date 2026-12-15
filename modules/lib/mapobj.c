// A v2 map's image read as the game reads it (mapobj.h).
#include "../../build/modules/sdk.h"
#include "mapobj.h"
#include "../mapview.h"

unsigned char ObjByte(unsigned int a) {
  Window(MAP_IMG + (a >> 9));
  return WINDOW[a & 511];
}
unsigned int ObjWord(unsigned int a) { return ObjByte(a) | (unsigned int)ObjByte(a + 1) << 8; }
void ObjPut(unsigned int a, unsigned char b) {
  Window(MAP_IMG + (a >> 9));
  WINDOW[a & 511] = b;
}

unsigned int ObjTable(void) { return ObjWord(MAP_BASE + MAP_HEADER_CHUNKS); }

unsigned char ObjChunks(void) { return ObjByte(MAP_KEY_CHUNKS) - 1; } // (MAPIMG.MOD's)

unsigned int ObjChunk(unsigned char index) {
  if (index >= ObjChunks()) return 0;
  return ObjWord(ObjTable() + ((unsigned int)index << 1));
}

unsigned char ObjNeighbour(unsigned char index, unsigned char side) {
  unsigned int a = ObjChunk(index);
  return a ? ObjByte(a + side) : index;
}

unsigned char ObjSize(unsigned int a) {
  unsigned char t = ObjByte(a), n = 3, c = t & 0xF0;
  if (!t) return 0;
  t &= 15;
  if (t == OBJ_TILE_FILL || t == OBJ_STAMP_FILL) n += 4;
  else if (t != OBJ_NONE) n += 2;
  if (c == COLLISION_DOOR << 4 || c == COLLISION_TEXT << 4 || c == COLLISION_LEDGE << 4 || c == COLLISION_SCRIPT << 4) ++n;
  return n;
}

unsigned int ObjAt(unsigned char chunk, unsigned char k) {
  unsigned int a = ObjChunk(chunk);
  unsigned char n;
  if (!a) return 0;
  a += CHUNK_HEAD;
  while (k-- && (n = ObjSize(a))) a += n;
  return a;
}

unsigned char ObjCount(unsigned char chunk) {
  unsigned int a = ObjAt(chunk, 0);
  unsigned char k = 0, n;
  if (a) while ((n = ObjSize(a))) {
    a += n;
    ++k;
  }
  return k;
}

void ObjBounds(unsigned int a, ObjBox* b) {
  unsigned char t = ObjByte(a) & 15;
  unsigned int s;
  b->x1 = ObjByte(a + 1);
  b->y1 = ObjByte(a + 2);
  b->x2 = b->x1 + 1;
  b->y2 = b->y1 + 1;
  if (t == OBJ_NONE_FILL) {
    b->x2 = ObjByte(a + 3);
    b->y2 = ObjByte(a + 4);
  }
  else if (t == OBJ_TILE_FILL || t == OBJ_STAMP_FILL) {
    b->x2 = ObjByte(a + 5);
    b->y2 = ObjByte(a + 6);
  }
  else if (t == OBJ_STAMP && (s = ObjWord(a + 3)) != 0) {
    b->x2 = b->x1 + ObjByte(s);
    b->y2 = b->y1 + ObjByte(s + 1);
  }
  if (b->x2 > 32) b->x2 = 32;
  if (b->y2 > 32) b->y2 = 32;
}

unsigned char ObjHit(unsigned char chunk, unsigned char x, unsigned char y, unsigned char before) {
  unsigned int a = ObjAt(chunk, 0);
  unsigned char k = 0, n, hit = MAP_NONE;
  ObjBox b;
  if (a) for (; k < before && (n = ObjSize(a)); ++k, a += n) {
    ObjBounds(a, &b);
    if (x >= b.x1 && x < b.x2 && y >= b.y1 && y < b.y2) hit = k;
  }
  return hit;
}
