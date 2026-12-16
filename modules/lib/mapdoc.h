#ifndef FATPAK_MODULE_MAPDOC_H
#define FATPAK_MODULE_MAPDOC_H
// The map editor's document (notes/MAP_EDITOR.md): a v2 .gbmap (beisbolgb's src/map_format.inc) as a table
// of lines in PSRAM, one fixed-size record per line of the file in its order, with a string table beside
// it for every field that isn't a plain decimal number and for names. MAPLOAD.MOD reads a file into it
// and builds the game's bytes from it (the image MAPVIEW.MOD draws), MAPSAVE.MOD writes it out again:
// a file it read and nothing changed comes out byte for byte (tests/test_map_doc.c). Shared by those
// modules and MAPVIEW.MOD (the blocks).
#include "psram.h"

// PSRAM blocks, all below the large-file add buffer at $0400 (MAPVIEW.MOD's and MAPLOAD.MOD's):
#define MAP_IMG 0x0200   // the image: the key, then the map at $4000 and its stamps (64 blocks: a v1 cache's too)
#define MAP_IMG_BLOCKS 64
#define MAP_TIL 0x0240   // tiles 0-255 (8 blocks)
#define MAP_CHK 0x0248   // chunks as drawn (MAPVIEW.MOD), 4 blocks each; MAPLOAD.MOD's and MAPSAVE.MOD's scratch
#define MAP_SLOTS 52     // chunk numbers below this keep their drawing; 9 more are drawn again each time
#define MAP_CHK_BLOCKS ((MAP_SLOTS + 9) * 4)
#define MAP_HASH 0x033C  // the strings' hash table while reading (256 refs: the first string of each hash)
#define MAP_LINES 0x033E // the document's lines, MAP_LINE_SIZE bytes each (128 blocks)
#define MAP_LINES_MAX 2048
#define MAP_STR 0x03BE   // its strings, NUL ended, a field's ref their offset from here (64 blocks)
#define MAP_STR_MAX 0x8000
#define MAP_DOC 0x03FE   // the document's state (MapDoc) and the stamps' table
// (0x03FF: MAP_PATH_BLOCK, a v1 build's cache path)

// a line's record
#define MAP_LINE_SIZE 32
#define LINE_KIND 0    // K_*
#define LINE_ARGS 1    // fields used
#define LINE_FLAGS 2   // LINE_READ_ONLY
#define LINE_STRINGS 4 // 16 bits: field i is a string's ref, not a number
#define LINE_COMMENT 6 // what follows ;, the record's name (a string ref), or NO_STRING
#define LINE_FIELDS 8  // 12 fields of 16 bits
#define MAP_FIELDS 12
#define NO_STRING 0xFFFF
#define LINE_READ_ONLY 1 // CHUNK: a line in it isn't understood, so it isn't edited

// kinds: lines kept as they are (field 0 the whole line, but BLANK), then the records by macro
#define K_KEPT 0      // a comment, INCLUDE
#define K_UNKNOWN 1   // not a record the editor knows (or bad fields): its chunk is read only
#define K_BLANK 2
#define K_MAP_BEGIN 3 // the records, in map_format.inc's order (MapKinds' names)
#define K_MAP_REVISION 4
#define K_BG_PALETTE 5
#define K_SPRITE_PALETTE 6
#define K_TEXTS 7
#define K_TEXT 8
#define K_DOORS 9
#define K_DOOR 10
#define K_CHUNKS 11
#define K_CHUNK 12
#define K_SPRITES 13
#define K_CHUNK_END 14
#define K_SCRIPTS 15
#define K_SCRIPT 16
#define K_ITEMS 17
#define K_ITEM 18
#define K_AREAS 19
#define K_AREA 20
#define K_ENCOUNTER 21
#define K_TILE_ANIMS 22
#define K_TILE_ANIM_LINEAR 23
#define K_TILE_ANIM_SCROLL 24
#define K_TILE_ANIM_SINE 25
#define K_TILE_ANIM_TEXTURE 26
#define K_MAP_END 27
#define K_OBJ 28      // objects: K_OBJ + map_loader.inc's MAP_OBJ_* (COLLISION is MAP_OBJ_NONE); field 0 the
#define K_OBJ_END 36  // collision (0-9, COLLISION_* below), the last field the extra byte when there is one
#define K_COUNT 36

#define OBJ_NONE 0 // map_loader.inc's MAP_OBJ_*
#define OBJ_NONE_FILL 1
#define OBJ_TILE 2
#define OBJ_TILE_FILL 3
#define OBJ_STAMP 4
#define OBJ_STAMP_FILL 5
#define OBJ_AVATAR 6
#define OBJ_META_SPRITE 7
#define COLLISION_DOOR 3 // the collisions with an extra byte in the background list; in the sprite list
#define COLLISION_TEXT 4 // everything from WATER (2) on
#define COLLISION_LEDGE 5
#define COLLISION_SCRIPT 7
#define COLLISIONS 10
#define EXTRA_BACKGROUND 0xB8 // by collision: door, text, ledge, script

// the document's state at MAP_DOC
typedef struct {
  unsigned char magic[2];   // 'M', '2': read and still in PSRAM
  unsigned int lines;       // in MAP_LINES
  unsigned int strings;     // bytes used at MAP_STR
  unsigned char crlf;       // its lines end in CR LF
  unsigned char eol;        // its last line ends in one
  unsigned char read_only;  // a line outside the chunks isn't understood
  unsigned char entry[8];   // its directory entry when read (time, date, size): changed on the card since?
  unsigned int revision;    // the MAP_REVISION line's index, or 0xFFFF
  unsigned char stamps;     // in the stamps' table (MAP_DOC_STAMPS)
  unsigned char chunks;     // CHUNK lines
  unsigned int image_end;   // MAPIMG.MOD's image's end: MAPEDIT.MOD puts a chunk it changed there (till $8000)
  unsigned char undos, redos; // MAPEDIT.MOD's edits to undo and redo (MAP_UNDO), since it was read or saved
  unsigned char changed;    // MAPCHUNK.MOD's edits (not undone) since it was read or saved
} MapDoc;
#define MAP_UNDO (MAP_IMG + 1) // the edits, MAP_UNDO_SIZE bytes each: the image's blocks below the map (a v2 map's)
#define MAP_UNDO_SIZE 128
#define MAP_UNDO_MAX 124
#define MAP_DOC_STAMPS 64 // the stamps' table in MAP_DOC: each the stamp's name ref, its image address
#define MAP_STAMPS_MAX 112

// macro names, in kind order from K_MAP_BEGIN, each NUL ended; and each kind's fewest and most fields
extern const char map_kind_names[];
extern const unsigned char map_kind_args[];
extern const char map_collision_names[];
#define KIND_PAD(k) ((k) >= K_OBJ ? 10 : (k) == K_BG_PALETTE || (k) == K_SPRITE_PALETTE ? 14 : 0)

// line i's record into the window, its address
unsigned char* MapLine(unsigned int i);
// the string at ref: its byte at n (a string crosses blocks)
unsigned char MapStrByte(unsigned int ref);
#endif
