// The map editor's document (mapdoc.h): what MAPLOAD.MOD, MAPIMG.MOD and MAPSAVE.MOD share.
#include "../../build/modules/sdk.h"
#include "mapdoc.h"

// each kind's fields from K_MAP_BEGIN: the fewest << 4 | the most
const unsigned char map_kind_args[] = {
  0x34, 0x11, 0x99, 0x99, 0x00, 0x22, 0x00, 0x55, 0x11, 0x88, 0x00, // MAP_BEGIN to SPRITES
  0x00, 0x00, 0x11, 0x00, 0x33, 0x11, 0x11, 0x44, 0x00, 0x55, // CHUNK_END to TILE_ANIM_LINEAR
  0x55, 0x55, 0x33, 0x00, // TILE_ANIM_SCROLL to MAP_END
  0x34, 0x56, 0x56, 0x78, 0x45, 0x67, 0x56, 0x45, // COLLISION to METASPRITE: collision and fields, then the extra byte
};

unsigned char* MapLine(unsigned int i) {
  Window(MAP_LINES + (i >> 4));
  return WINDOW + ((i & 15) << 5);
}

unsigned char MapStrByte(unsigned int ref) {
  Window(MAP_STR + (ref >> 9));
  return WINDOW[ref & 511];
}
