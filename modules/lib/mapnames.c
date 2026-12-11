// The map editor's names (mapdoc.h): map_format.inc's macros and the collisions, for MAPLOAD.MOD's reading
// and MAPSAVE.MOD's writing (not MAPIMG.MOD: its page has no room for them)
#include "../../build/modules/sdk.h"
#include "mapdoc.h"

// map_format.inc's macros from K_MAP_BEGIN (the objects' COLLISION is MAP_OBJ_NONE's)
const char map_kind_names[] =
  "MAP_BEGIN\0MAP_REVISION\0BG_PALETTE\0SPRITE_PALETTE\0TEXTS\0TEXT\0DOORS\0DOOR\0CHUNKS\0CHUNK\0SPRITES\0"
  "CHUNK_END\0SCRIPTS\0SCRIPT\0ITEMS\0ITEM\0AREAS\0AREA\0ENCOUNTER\0TILE_ANIMS\0TILE_ANIM_LINEAR\0"
  "TILE_ANIM_SCROLL\0TILE_ANIM_SINE\0TILE_ANIM_TEXTURE\0MAP_END\0COLLISION\0COLLISION_FILL\0TILE\0"
  "TILE_FILL\0STAMP\0STAMP_FILL\0AVATAR\0METASPRITE\0";

// map_loader.inc's MAP_COLLISION_* without the prefix, by number
const char map_collision_names[] = "NONE\0SOLID\0WATER\0DOOR\0TEXT\0LEDGE\0GRASS\0SCRIPT\0TEAM\0ITEM\0";
