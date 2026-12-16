// MAPIMG: builds the game's bytes from the map editor's document (lib/mapdoc.h), the image MAPVIEW.MOD draws
// (notes/MAP_EDITOR.md). Run by the browser's ViewMap (MAP_RUN with MAP_IMAGE) after MAPLOAD.MOD read the map,
// or for FILE > REBUILD (the stamps read again, the map not), with the map's folder as module_dir; returns
// MAP_RUN with run 0 for MAPVIEW.MOD and state MAP_PARSED.
//
// The image is what MAPVIEW.MOD's cache of a v1 map is (ASM.MOD's build of it, ASM_LOOSE): a key at 0 with
// the tileset's path, the map at $4000 and map_stamps.gbstamp's stamps after it, the names the map doesn't
// define 0 (scripts, other maps, the game's constants). tests/test_map_doc.py compares the two. Two passes
// over the lines: the first finds where each table, chunk and area goes (forward references, as the
// assembler's FOR tables and constants have them), the second writes the bytes.
#include "../build/modules/sdk.h"
#include "lib/mapread.h"
#include "lib/text.h"
#include "mapview.h"

#define MAP 0x4000 // where the image has the map
#define KEY_VERSION 1 // the image's key (mapview.c's)
#define KEY_ENTRY 5
#define KEY_CHUNKS 14 // the chunk table's entries + 1 (a v1 map's cache: 0)
#define KEY_TILES 16
#define MAX_CHUNKS 128
#define MAX_TEXTS 64
#define MAX_AREAS 16

static MapContext* m;
static unsigned char rec[MAP_LINE_SIZE]; // a line's record
static unsigned int pc; // the image address written next

// the layout (the first pass): what each table's label is, and each chunk's and area's names and addresses
static unsigned int at_text, at_doors, at_chunks, at_scripts, at_items, at_areas, at_anims, map_end;
static unsigned int area_at[MAX_AREAS];
static unsigned char area_count[MAX_AREAS];
static unsigned char chunks, texts, areas, anims, area_open;
static char prefix[24]; // "MAP_" and the map's name in capitals and "_": its own constants' start
static unsigned int memo_ref, memo_value; // Eval's last string (a chunk's area, the same in every chunk)

// the layout's names and chunks' addresses, words in PSRAM (MapLoad's last blocks: the page has no room)
#define TABLES MAP_READ_TABLES
#define CHUNK_REF 0 // each chunk's name (a ref)
#define CHUNK_AT (MAX_CHUNKS * 2) // its address
#define TEXT_REF (MAX_CHUNKS * 4) // each TEXT's name
#define AREA_REF (MAX_CHUNKS * 4 + MAX_TEXTS * 2) // each AREA's
static unsigned char* Table(unsigned int at) {
  Window(TABLES + (at >> 9));
  return WINDOW + (at & 511);
}
static unsigned int TableGet(unsigned int at) {
  unsigned char* p = Table(at);
  return p[0] | (unsigned int)p[1] << 8;
}
static void TableSet(unsigned int at, unsigned int v) {
  unsigned char* p = Table(at);
  p[0] = (unsigned char)v;
  p[1] = v >> 8;
}

static unsigned char counting; // Layout's pass: pc moves, nothing's written, the labels are noted

static unsigned int Field(unsigned char i) { return rec[LINE_FIELDS + (i << 1)] | (unsigned int)rec[LINE_FIELDS + (i << 1) + 1] << 8; }
static unsigned char IsString(unsigned char i) { return (unsigned char)((i < 8 ? rec[LINE_STRINGS] >> i : rec[LINE_STRINGS + 1] >> (i - 8)) & 1); }

static void Out(unsigned char b) {
  if (!counting) {
    Window(MAP_IMG + (pc >> 9));
    WINDOW[pc & 511] = b;
  }
  ++pc;
}
static void OutWord(unsigned int w) {
  Out((unsigned char)w);
  Out(w >> 8);
}

// the string at ref into line (up to 255 characters)
static void Text(unsigned int ref) {
  unsigned char i = 0, c;
  while (i < 255 && (c = MapStrByte(ref + i))) line[i++] = c;
  line[i] = 0;
  len = i;
}

// which of refs' strings the n characters at s are (0 if none)
static unsigned char Index(const char* s, unsigned char n, unsigned int refs, unsigned char count) {
  unsigned char i, k;
  unsigned int ref;
  for (k = 0; k < count; ++k) {
    ref = TableGet(refs + (k << 1));
    for (i = 0; i < n && MapStrByte(ref + i) == (unsigned char)s[i]; ++i);
    if (i == n && !MapStrByte(ref + n)) return k;
  }
  return 0;
}

// a number: decimal, $hex, %binary, or a name: the map's own constants (MAP_<NAME>_CHUNK_, _TEXT_, _AREA_)
// and the prelude's MAP_AVATAR_*; any other name is 0, as ASM_LOOSE links it for a v1 map's cache
static const char avatars[] = "MAP_AVATAR_RIGHT\0MAP_AVATAR_UP\0MAP_AVATAR_DOWN\0MAP_AVATAR_WANDER\0";
static const unsigned char avatar_values[] = { 64, 128, 192, 8 };
static unsigned int Term(const char* s, unsigned char n) {
  unsigned int v = 0;
  unsigned char i = 0, c, d, base = 10, p;
  if (*s == '$') base = 16;
  else if (*s == '%') base = 2;
  else if ((unsigned char)(*s - '0') >= 10) { // a name
    for (p = 0; prefix[p] && p < n && s[p] == prefix[p]; ++p);
    if (!prefix[p]) {
      s += p;
      n -= p;
      if (n > 6 && Which("CHUNK_\0", s, 6) == 0) return Index(s + 6, n - 6, CHUNK_REF, chunks);
      if (n > 5 && Which("TEXT_\0", s, 5) == 0) return Index(s + 5, n - 5, TEXT_REF, texts);
      if (n > 5 && Which("AREA_\0", s, 5) == 0) return Index(s + 5, n - 5, AREA_REF, areas);
      return 0;
    }
    return (c = Which(avatars, s, n)) == 0xFF ? 0 : avatar_values[c];
  }
  if (base != 10) ++i;
  for (; i < n; ++i) {
    c = s[i];
    if (c == '_') continue;
    d = (unsigned char)(c - '0') < 10 ? c - '0' : (unsigned char)((c | 0x20) - 'a') < 6 ? (c | 0x20) - 'a' + 10 : 0;
    v = base == 16 ? v << 4 | d : base == 2 ? v << 1 | d : (v << 3) + (v << 1) + d;
  }
  return v;
}
// a string field's value: terms joined by |
static unsigned int Eval(unsigned int ref) {
  unsigned int v = 0;
  unsigned char i = 0, start;
  if (ref == memo_ref) return memo_value;
  Text(ref);
  while (i < len) {
    while (line[i] == ' ') ++i;
    for (start = i; i < len && line[i] != '|' && line[i] != ' '; ++i);
    if (i > start) v |= Term(line + start, i - start);
    while (line[i] == ' ') ++i;
    if (line[i] == '|') ++i;
  }
  memo_ref = ref;
  return memo_value = v;
}

// field i as a byte
static void Byte(unsigned char i) {
  if (counting) ++pc;
  else Out((unsigned char)(IsString(i) ? Eval(Field(i)) : Field(i)));
}

// field i as a label's address: a stamp's, else 0 (a label the map doesn't define)
static void Label(unsigned char i) {
  unsigned int ref = Field(i), w = 0;
  unsigned char k, *s;
  if (!counting && IsString(i)) {
    Window(MAP_DOC);
    for (k = 0, s = WINDOW + MAP_DOC_STAMPS; k < doc.stamps; ++k, s += 4)
      if ((s[0] | (unsigned int)s[1] << 8) == ref) {
        w = s[2] | (unsigned int)s[3] << 8;
        break;
      }
  }
  OutWord(w);
}

// field i (a chunk's name, the same string as that chunk's) as the chunk's number, 0 if there's none
static void Link(unsigned char i) {
  unsigned int ref = Field(i);
  unsigned char k = 0;
  if (!counting && IsString(i)) while (k < chunks && TableGet(CHUNK_REF + (k << 1)) != ref) ++k;
  Out(k < chunks ? k : 0);
}

// a TEXT's string: its bytes as RGBDS's DB has them without a charmap, and a 0
static void String(void) {
  unsigned char k = 1, c;
  if (IsString(1)) {
    Text(Field(1));
    memo_ref = NO_STRING; // (Text took line)
    if (line[0] == '"') {
      while (k < len && (c = line[k++]) != '"') {
        if (c == '\\' && k < len) {
          c = line[k++];
          c = c == 'n' ? 10 : c == 't' ? 9 : c == 'r' ? 13 : c == '0' ? 0 : c;
        }
        Out(c);
      }
      Out(0);
      return;
    }
  }
  Byte(1);
  Out(0);
}

// the area that's open, closed (its encounters' end)
static void AreaEnd(void) {
  if (area_open) Out(0);
  area_open = 0;
}

// the record in rec as the game's bytes at pc (map_format.inc's macros)
static void Bytes(void) {
  unsigned char kind = rec[LINE_KIND], i, type, n = rec[LINE_ARGS];
  unsigned int f;
  switch (kind) {
    case K_MAP_BEGIN:
      if (counting) { // the map's name in capitals: its own constants' start
        Text(Field(0));
        memo_ref = NO_STRING;
        PutText(prefix, "MAP_");
        for (i = 0; i < len && i < sizeof(prefix) - 6; ++i) prefix[4 + i] = line[i] >= 'a' && line[i] <= 'z' ? line[i] - 32 : line[i];
        prefix[4 + i] = '_';
        prefix[5 + i] = 0;
      }
      Out(0); // BANK of a metasprite: a label the map doesn't define
      OutWord(pc + 22); // the palettes, after the header
      OutWord(at_text);
      OutWord(at_doors);
      OutWord(at_chunks);
      OutWord(at_scripts);
      OutWord(at_items);
      OutWord(at_areas);
      OutWord(at_anims);
      for (i = 0; i < 6; ++i) Out(0); // the tilesets' banks and addresses
      break;
    case K_BG_PALETTE:
    case K_SPRITE_PALETTE:
      for (i = 0; i < 9; i += 3) {
        if (counting) pc += 2;
        else OutWord((IsString(i + 2) ? Eval(Field(i + 2)) : Field(i + 2)) << 10 |
                     (IsString(i + 1) ? Eval(Field(i + 1)) : Field(i + 1)) << 5 | (IsString(i) ? Eval(Field(i)) : Field(i)));
      }
      break;
    case K_TEXTS:
      if (counting) at_text = pc;
      break;
    case K_TEXT:
      if (counting && texts < MAX_TEXTS) TableSet(TEXT_REF + (texts++ << 1), Field(0));
      String();
      break;
    case K_DOORS:
      if (counting) at_doors = pc;
      break;
    case K_DOOR:
      for (i = 0; i < 5; ++i) Byte(i);
      break;
    case K_CHUNKS:
      if (counting) at_chunks = pc;
      f = IsString(0) ? 0 : Field(0);
      for (i = 0; i < f && i < MAX_CHUNKS; ++i) OutWord(i < chunks ? TableGet(CHUNK_AT + (i << 1)) : 0);
      break;
    case K_CHUNK:
      if (counting && chunks < MAX_CHUNKS) {
        TableSet(CHUNK_REF + (chunks << 1), Field(0));
        TableSet(CHUNK_AT + (chunks++ << 1), pc);
      }
      for (i = 1; i < 4; ++i) Byte(i);
      for (; i < 8; ++i) Link(i);
      break;
    case K_SPRITES:
    case K_CHUNK_END:
      Out(0);
      break;
    case K_SCRIPTS:
      if (counting) at_scripts = pc;
      break;
    case K_SCRIPT:
      Out(0); // BANK and address of a label the map doesn't define
      OutWord(0);
      break;
    case K_ITEMS:
      if (counting) at_items = pc;
      break;
    case K_ITEM:
      for (i = 0; i < 3; ++i) Byte(i);
      break;
    case K_AREAS:
      if (counting) at_areas = pc;
      f = IsString(0) ? 0 : Field(0);
      for (i = 0; i < f && i < MAX_AREAS; ++i) OutWord(i < areas ? area_at[i] : 0);
      break;
    case K_AREA:
      AreaEnd();
      if (counting && areas < MAX_AREAS) {
        TableSet(AREA_REF + (areas << 1), Field(0));
        area_at[areas++] = pc;
      }
      Out(area_count[areas - 1]);
      area_open = 1;
      break;
    case K_ENCOUNTER:
      if (counting && areas) ++area_count[areas - 1];
      for (i = 0; i < 4; ++i) Byte(i);
      break;
    case K_TILE_ANIMS:
      AreaEnd();
      if (counting) at_anims = pc;
      Out(anims);
      break;
    case K_TILE_ANIM_LINEAR:
    case K_TILE_ANIM_SCROLL:
    case K_TILE_ANIM_SINE:
      if (counting) ++anims;
      Out(kind - K_TILE_ANIM_LINEAR); // its TILE_ANIM_TYPE_*
      for (i = 0; i < 5; ++i) Byte(i);
      break;
    case K_TILE_ANIM_TEXTURE:
      if (counting) ++anims;
      Out(3);
      Byte(0);
      Out(0); // BANK and address of its frames: a label the map doesn't define
      OutWord(0);
      Byte(2);
      break;
    case K_MAP_END:
      if (counting) map_end = pc;
      break;
    default:
      if (kind < K_OBJ) break; // (lines kept as they are, MAP_REVISION)
      type = kind - K_OBJ;
      Out(type | (unsigned char)Field(0) << 4);
      Byte(1); // x, y
      Byte(2);
      if (type == OBJ_NONE_FILL) {
        Byte(3);
        Byte(4);
      }
      else if (type == OBJ_TILE) {
        Byte(3);
        Byte(4);
      }
      else if (type == OBJ_TILE_FILL) {
        Byte(5);
        Byte(6);
        Byte(3);
        Byte(4);
      }
      else if (type == OBJ_STAMP || type == OBJ_META_SPRITE) Label(3);
      else if (type == OBJ_STAMP_FILL) {
        Label(5);
        Byte(3);
        Byte(4);
      }
      else if (type == OBJ_AVATAR) {
        Label(3);
        Byte(4);
      }
      if (n == (map_kind_args[kind - K_MAP_BEGIN] & 15)) Byte(n - 1); // the extra byte
  }
}

// every line's bytes from MAP (counting: only where they'd go)
static void Pass(unsigned char count) {
  unsigned int i;
  unsigned char k, *from;
  counting = count;
  pc = MAP;
  area_open = 0;
  memo_ref = NO_STRING;
  for (i = 0; i < doc.lines; ++i) {
    from = MapLine(i);
    for (k = 0; k < MAP_LINE_SIZE; ++k) rec[k] = from[k];
    Bytes();
  }
}

// map_stamps.gbstamp (from the map's folder or above it) after the map: each label a stamp (its name in the
// document's strings, the stamps' table), each DB's numbers its bytes; none if there's no such file
static void Stamps(void) {
  unsigned char i, *s;
  unsigned int ref;
  char* p;
  doc.stamps = 0;
  if (MapLoad("map_stamps.gbstamp", 0)) return;
  counting = 0;
  while (MapReadLine()) {
    for (p = line; *p == ' ' || *p == '\t'; ++p);
    for (i = 0; IsName(p[i]); ++i);
    if (i && p[i] == ':' && (unsigned char)(*p - '0') >= 10) { // a label (GBStamps:: too, which has no bytes)
      if (doc.stamps == MAP_STAMPS_MAX) Fail(S_MAP_TOO_BIG);
      ref = Intern(p, i);
      Window(MAP_DOC);
      s = WINDOW + MAP_DOC_STAMPS + (doc.stamps++ << 2);
      s[0] = (unsigned char)ref;
      s[1] = ref >> 8;
      s[2] = (unsigned char)pc;
      s[3] = pc >> 8;
    }
    else if (i == 2 && (p[0] | 0x20) == 'd' && (p[1] | 0x20) == 'b') { // its numbers
      p += 2;
      while (1) {
        while (*p == ' ' || *p == '\t') ++p;
        for (i = 0; p[i] && p[i] != ',' && p[i] != ';' && p[i] != ' '; ++i);
        if (!i) break;
        if (pc >= MAP + 0x4000) Fail(S_MAP_TOO_BIG);
        Out((unsigned char)Term(p, i));
        p += i;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p != ',') break;
        ++p;
      }
    }
  }
  number = 0;
}

// the image: the key (its tileset's path from MAP_BEGIN's: _HousesTiles is img/maps/houses.tiles), the map,
// its stamps after it
static void Image(void) {
  unsigned int i;
  unsigned char k, c;
  char* d;
  chunks = texts = areas = anims = 0;
  for (k = 0; k < MAX_AREAS; ++k) area_count[k] = 0;
  at_text = at_doors = at_chunks = at_scripts = at_items = at_areas = at_anims = map_end = 0;
  prefix[0] = 0;
  Pass(1);
  if (pc >= MAP + 0x4000) Fail(S_MAP_TOO_BIG);
  Stamps();
  doc.image_end = pc;
  Pass(0);
  Window(MAP_IMG);
  for (i = 0; i < 512; ++i) WINDOW[i] = 0;
  WINDOW[0] = 'F';
  WINDOW[1] = 'P';
  WINDOW[2] = 'M';
  WINDOW[3] = 'C';
  WINDOW[4] = KEY_VERSION;
  for (k = 0; k < 8; ++k) WINDOW[KEY_ENTRY + k] = doc.entry[k];
  WINDOW[KEY_CHUNKS] = chunks + 1; // (the image's chunk count: MAPEDIT.MOD moves a chunk it edits past the rest)
  for (i = 0; i < doc.lines; ++i) {
    if (MapLine(i)[LINE_KIND] != K_MAP_BEGIN) continue;
    for (k = 0; k < MAP_LINE_SIZE; ++k) rec[k] = WINDOW[((i & 15) << 5) + k];
    if (!IsString(1)) break;
    Text(Field(1));
    Window(MAP_IMG);
    d = PutText((char*)WINDOW + KEY_TILES, "img/maps/");
    for (k = 1; k + 5 < len; ++k) {
      c = line[k];
      if (c >= 'A' && c <= 'Z') {
        if (k > 1) *d++ = '_';
        c |= 0x20;
      }
      *d++ = c;
    }
    *PutText(d, ".tiles") = 0;
    break;
  }
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char* d;
  unsigned char i;
  m = context;
  ModBox(Str(S_MAP_READING));
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  if (doc.magic[0] != 'M' || doc.magic[1] != '2') Fail(S_MAP_UNREADABLE);
  Image();
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  m->v2 = 1;
  m->kept = 0;
  m->state = MAP_PARSED;
  m->run = 0;
  return MAP_RUN;
}
