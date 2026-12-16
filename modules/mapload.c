// MAPLOAD: opens a .gbmap for MAPVIEW.MOD (notes/MAP_EDITOR.md), which runs it (MAP_RUN with MAP_LOAD) for
// every state but MAP_RESUME and MAP_PARSED; the browser's ViewMap runs it with the map's folder as module_dir
// and the map open. A v2 map (beisbolgb's src/map_format.inc: MAP_BEGIN before its tileset's name) is read into
// the map editor's document (lib/mapdoc.h), for MAPIMG.MOD to build the image MAPVIEW.MOD draws (MAP_RUN
// with MAP_IMAGE); the menu's REBUILD, SAVE and SAVE AS go on to MAPIMG.MOD and MAPSAVE.MOD, REVERT reads it
// again. A v1 map (gbmapeditor's DB lines) is viewed from a cache, /GBCSYS/CACHE/<its path>.cache: ASM.MOD's
// and LINK.MOD's image of a wrapper this module writes (Wrapper): a key at $0000 (the map's directory entry, so
// an edited map is built again, and its tileset's path), /GBCSYS/MAPVIEW.INC, then the map and
// map_stamps.gbstamp at $4000 of bank 1. Names the map uses that those don't define are 0 (ASM_LOOSE). The
// first view and one after the map changed return MAP_BUILD; the host builds it and runs this again (MAP_BUILT),
// which reports an error or has it viewed. A v1 map can't be saved.
//
// A v2 map is read whole into PSRAM (ModLoad, into MAP_CHK: drawn chunks are drawn again after) and each line
// becomes a record (MAP_LINE_SIZE bytes): the macro, its fields as numbers where they're plain decimal and
// the rest as strings, and the comment after it. A line it doesn't know is kept as it is, and the chunk it's
// in is read only. Strings are kept once (a hash table at MAP_HASH), so a field naming a stamp or a chunk
// is that one's own string, and the same ref.
#include "../build/modules/sdk.h"
#include "lib/mapread.h"
#include "lib/text.h"
#include "mapview.h"
#ifndef HOST_TEST
#include "../src/fatfs/lib/ff.h" // FIL and FATFS, read through ModStat's pointers
#endif

static MapContext* m;
static unsigned char rec[MAP_LINE_SIZE]; // a line's record
static unsigned int chunk_line; // the CHUNK line the lines read are in, or NO_STRING

// the image's key, at image address 0 (MAPIMG.MOD's too): magic, version, the map's directory entry (time,
// date and size), then the tileset's path from KEY_TILES, NUL ended
#define KEY_VERSION 1
#define KEY_ENTRY 5
#define KEY_SIZE 13
#define KEY_TILES 16
#define WRAP 0x0200   // a v1 map's wrapper, 4 blocks (ASM.MOD reads it from here)
#define WRAP_MAX 2048
static unsigned char key[KEY_SIZE];
static char tiles[48]; // the tileset's path: "img/maps/", the label's snake case, ".tiles"
static unsigned int wrap_n; // the wrapper's length

// a name's file, from the map's folder or one above it: 0 there, 1 not, 2 bigger than blocks
static unsigned char Load(const char* name, unsigned int block, unsigned char blocks) {
  ModuleLoad load;
  load.block = block;
  load.blocks = blocks;
  return ModLoad(name, &load);
}

// --- Opening ---------------------------------------------------------------------------------------------

// MAPCHUNK.MOD's template's length (MAP_TEMPLATE)
static unsigned int TemplateSize(void) { return m->result | (unsigned int)m->status << 8; }
// the map's text at pos into line, its bytes: the file's, or the template's (in MAP_CHK, MapLoad's)
static unsigned char Read(unsigned int pos) {
  unsigned char i;
  if (m->state != MAP_TEMPLATE) return ModRead(pos, line, MODULE_SOURCE_CHUNK);
  for (i = 0; i < MODULE_SOURCE_CHUNK && pos < TemplateSize(); ++i, ++pos) {
    Window(MAP_CHK + (pos >> 9));
    line[i] = WINDOW[pos & 511];
  }
  return i;
}

static unsigned char Same(const char* a, const char* b) { // a starts with b
  while (*b) if (*a++ != *b++) return 0;
  return 1;
}
// the map's tileset: the first _...Tiles name in its first 4 KiB (the header's), as
// img/maps/snake_case.tiles in tiles, else "". ModRead (into line): before anything closes the map.
// A MAP_BEGIN before it: a v2 map (m->v2)
static void TilesPath(void) {
  char name[40], *dst, c;
  unsigned char n = 0, got, i;
  unsigned int pos = 0;
  tiles[0] = m->v2 = 0;
  while (pos < 4096 && (got = Read(pos))) {
    for (i = 0; i < got; ++i) {
      c = line[i];
      if (IsName(c)) { // a name's
        if (n < sizeof(name) - 1) name[n++] = c;
        continue;
      }
      name[n] = 0;
      if (n == 9 && Same(name, "MAP_BEGIN")) m->v2 = 1;
      if (n > 6 && name[0] == '_' && Same(name + n - 5, "Tiles")) {
        dst = PutText(tiles, "img/maps/"); // _WorldSpritesTiles: img/maps/world_sprites.tiles
        for (i = 1; i < n - 5; ++i) {
          c = name[i];
          if (c >= 'A' && c <= 'Z') {
            if (i > 1) *dst++ = '_';
            c |= 0x20;
          }
          *dst++ = c;
        }
        *PutText(dst, ".tiles") = 0;
        return;
      }
      n = 0;
    }
    pos += got;
  }
  if (pos) return;
  if (m->state != MAP_NEW) Fail(S_MAP_UNREADABLE); // (REVERT's when it's gone)
  m->run = MAP_CHUNK; // an empty file: a new map's template (MAPCHUNK.MOD's), then this again (MAP_TEMPLATE)
}

// the map's directory entry (time, date and size) into key, from the host's file (the map until a
// ModLoad closes it). HOST_TEST: none
static void Entry(void) {
#ifndef HOST_TEST
  FIL* f = (FIL*)(unsigned short)ModStat(MODULE_STAT_FILE);
  FATFS* fs = (FATFS*)(unsigned short)ModStat(MODULE_STAT_FS);
  unsigned char i, *e;
  if (ModSector(f->dir_sect, MAP_TIL)) return; // (the tiles' blocks: read after)
  Window(MAP_TIL);
  e = WINDOW + (unsigned short)(f->dir_ptr - fs->win) + 22;
  for (i = 0; i < 4; ++i) key[KEY_ENTRY + i] = e[i]; // time, date
  for (i = 0; i < 4; ++i) key[KEY_ENTRY + 4 + i] = e[6 + i]; // size
#endif
}

// the image's key and tileset's path into key and tiles
static void FromKey(void) {
  unsigned char i;
  Window(MAP_IMG);
  for (i = 0; i < KEY_SIZE; ++i) key[i] = WINDOW[i];
  for (i = 0; i < sizeof(tiles) - 1 && (tiles[i] = WINDOW[KEY_TILES + i]) != 0; ++i);
  tiles[i] = 0;
}

// /GBCSYS/CACHE/<the map's path>.cache into line
static void CachePath(void) {
  *PutText(PutText(PutText(PutText(PutText(line, "/GBCSYS/CACHE"), m->dir), "/"), m->name), ".cache") = 0;
}

// the cache into MAP_IMG, if it's there and its key is the map's (or the host just wrote it); its key
// and tileset's path into key and tiles
static unsigned char Cached(void) {
  unsigned char i;
  CachePath();
  if (Load(line + 1, MAP_IMG, MAP_IMG_BLOCKS)) return 0;
  Window(MAP_IMG);
  for (i = 0; i < KEY_ENTRY; ++i) if (WINDOW[i] != key[i]) return 0; // magic and version
  if (m->state != MAP_BUILT) for (; i < KEY_SIZE; ++i) if (WINDOW[i] != key[i]) return 0;
  FromKey();
  return 1;
}

static void Out(const char* s) {
  while (*s && wrap_n < WRAP_MAX) {
    Window(WRAP + (wrap_n >> 9));
    WINDOW[wrap_n & 511] = *s++;
    ++wrap_n;
  }
}

static void OutNumber(unsigned char n) {
  char digits[4];
  *PutNumber(digits, n) = 0;
  Out(digits);
}

// the wrapper ASM.MOD builds, and the build's context: the key and the tileset's path,
// /GBCSYS/MAPVIEW.INC (found from the map's folder up, like any include), then the map and the stamps file
// (if there is one) at $4000; and the cache's path for the host at MAP_PATH_BLOCK. MAP_BUILD
static unsigned char Wrapper(void) {
  unsigned char i;
  unsigned char* b = (unsigned char*)&m->build;
  for (i = 0; i < sizeof(AsmContext); ++i) b[i] = 0;
  wrap_n = 0;
  Out("SECTION \"FatPak map key\", ROM0[0]\n DB ");
  for (i = 0; i < KEY_SIZE; ++i) {
    OutNumber(key[i]);
    Out(", ");
  }
  Out("0, 0, 0\n DB \"");
  Out(tiles);
  Out("\", 0\n");
  Out("INCLUDE \"GBCSYS/MAPVIEW.INC\"\n"); // what maps take from the game's headers (data/mapview.inc)
  Out("SECTION \"FatPak map\", ROMX[$4000], BANK[1]\nINCLUDE \"");
  Out(m->name);
  Out("\"\n");
  if (Load("map_stamps.gbstamp", MAP_TIL, 0) == 2) Out("INCLUDE \"map_stamps.gbstamp\"\n");
  m->build.kind = ASM_DOC | ASM_TEXT | ASM_LOOSE;
  m->build.text_block = WRAP;
  m->build.text_length = wrap_n;
  CachePath();
  Window(MAP_PATH_BLOCK);
  for (i = 0; (WINDOW[i] = line[i]) != 0; ++i);
  return MAP_BUILD;
}

// a box until a key, its lines strings one and two (ModMenu's: ModBox keeps 19 characters in all)
static void Say(unsigned int one, unsigned int two) {
  ModString(line, one);
  ModString(line + BOX_STRIDE, two);
  ModMenu(line, 2, 0xFF);
  while (!ModKey());
  ModHideBox();
}

// what the host's build said, in a box until a key; the view closed
static unsigned char Report(void) {
  char* end = line;
  unsigned char rows = 2;
  if (m->state == MAP_LARGE) {
    Say(S_MAP_LARGE, S_MAP_LARGE + 1);
    return 0;
  }
  if (!m->result) { // status is only set when ASM.MOD and LINK.MOD ran: the file, line and error, as FILE > BUILD shows them
    if (m->build.file) *PutText(line, m->build.name + m->build.base) = 0;
    else ModString(line, S_MAP_WRAPPER);
    line[BOX_STRIDE - 1] = 0;
    ModString(PutNumber(ModString(line + BOX_STRIDE, S_PART(S_BUILD_LINE, 0)), m->build.line), S_PART(S_BUILD_LINE, 1));
    ModString(line + 2 * BOX_STRIDE, S_ERR_SYNTAX + m->status - 1);
    rows = 3;
  }
  else {
    ModString(line, S_MAP_CANT_BUILD);
    ModString(PutNumber(ModString(line + BOX_STRIDE, S_PART(S_MAP_ERROR_N, 0)), m->result), S_PART(S_MAP_ERROR_N, 1));
  }
  ModMenu(end, rows, 0xFF);
  while (!ModKey());
  return 0;
}

// the tiles MAPVIEW.MOD draws with: none until a file has them, img/ui_font.tiles 0-127, the tileset 128-255
static void Tiles(void) {
  unsigned int i;
  for (i = 0; i < 8 * 512; ++i) {
    Window(MAP_TIL + (i >> 9));
    WINDOW[i & 511] = 0;
  }
  Load("img/ui_font.tiles", MAP_TIL, 4);
  if (tiles[0]) Load(tiles, MAP_TIL + 4, 4);
}

// --- Parsing --------------------------------------------------------------------------------------------

static void SetField(unsigned char i, unsigned int value) {
  rec[LINE_FIELDS + (i << 1)] = (unsigned char)value;
  rec[LINE_FIELDS + (i << 1) + 1] = value >> 8;
}

static void Store(void) {
  unsigned char* to;
  unsigned char i;
  if (doc.lines == MAP_LINES_MAX) Fail(S_MAP_TOO_BIG);
  to = MapLine(doc.lines++);
  for (i = 0; i < MAP_LINE_SIZE; ++i) to[i] = rec[i];
}

// the line as it is: kept (a comment, INCLUDE, spaces), or unknown (its chunk read only)
static void Keep(unsigned char kind) {
  rec[LINE_KIND] = kind;
  rec[LINE_ARGS] = 1;
  rec[LINE_STRINGS] = 1;
  SetField(0, Intern(line, len));
  if (kind == K_UNKNOWN) {
    if (chunk_line != NO_STRING) MapLine(chunk_line)[LINE_FLAGS] |= LINE_READ_ONLY;
    else doc.read_only = 1;
  }
}

// line's record into rec (cleared first)
static void Parse(void) {
  char *p = line, *start, *end, *word;
  unsigned char kind, n, i, q, depth, lo, hi, w;
  unsigned int value, mask = 0;
  for (i = 0; i < MAP_LINE_SIZE; ++i) rec[i] = 0;
  rec[LINE_COMMENT] = rec[LINE_COMMENT + 1] = 0xFF;
  if (!len) {
    rec[LINE_KIND] = K_BLANK;
    return;
  }
  while (*p == ' ' || *p == '\t') ++p;
  if (!*p || *p == ';') return Keep(K_KEPT);
  for (word = p; IsName(*p); ++p);
  w = (unsigned char)(p - word);
  if ((kind = Which(map_kind_names, word, w)) == 0xFF || (*p && *p != ' ' && *p != '\t' && *p != ';'))
    return Keep(w == 7 && Which("INCLUDE\0", word, 7) == 0 ? K_KEPT : K_UNKNOWN);
  kind += K_MAP_BEGIN;
  n = 0;
  while (1) { // the fields, at commas outside quotes and brackets
    while (*p == ' ' || *p == '\t') ++p;
    if (!*p || *p == ';') {
      if (n) return Keep(K_UNKNOWN); // (a comma with nothing after it)
      break;
    }
    start = p;
    q = depth = 0;
    while (*p && (q || depth || (*p != ',' && *p != ';'))) {
      if (*p == '"') q ^= 1;
      else if (q && *p == '\\' && p[1]) ++p;
      else if (!q && (*p == '(' || *p == '[')) ++depth;
      else if (!q && (*p == ')' || *p == ']') && depth) --depth;
      ++p;
    }
    for (end = p; end > start && (end[-1] == ' ' || end[-1] == '\t'); --end);
    w = (unsigned char)(end - start);
    if (n == MAP_FIELDS || !w) return Keep(K_UNKNOWN);
    value = 0;
    if (kind >= K_OBJ && !n) { // an object's collision, by name
      if ((value = Which(map_collision_names, start, w)) == 0xFF) return Keep(K_UNKNOWN);
    }
    else {
      for (i = 0; i < w && (unsigned char)(start[i] - '0') < 10; ++i) value = (value << 3) + (value << 1) + (start[i] - '0');
      if (i != w || w > 4 || (w > 1 && *start == '0')) { // not a plain decimal number: a string
        value = Intern(start, w);
        mask |= 1 << n;
      }
    }
    SetField(n++, value);
    if (*p != ',') break;
    ++p; // (a field must follow)
  }
  lo = map_kind_args[kind - K_MAP_BEGIN] >> 4;
  hi = map_kind_args[kind - K_MAP_BEGIN] & 15;
  if (n < lo || n > hi) return Keep(K_UNKNOWN);
  rec[LINE_KIND] = kind;
  rec[LINE_ARGS] = n;
  rec[LINE_STRINGS] = (unsigned char)mask;
  rec[LINE_STRINGS + 1] = mask >> 8;
  if (*p == ';') {
    ++p;
    value = Intern(p, (unsigned char)(line + len - p));
    rec[LINE_COMMENT] = (unsigned char)value;
    rec[LINE_COMMENT + 1] = value >> 8;
  }
}

// the map from the host's file read whole into the document, line by line (its directory entry: Entry's)
static void ReadMap(void) {
  unsigned char i;
  for (i = 0; i < 8; ++i) doc.entry[i] = key[KEY_ENTRY + i];
  if (MapLoad(m->state == MAP_TEMPLATE ? 0 : m->name, TemplateSize())) Fail(S_MAP_UNREADABLE);
  doc.magic[0] = 'M';
  doc.magic[1] = '2';
  doc.revision = chunk_line = NO_STRING;
  MapHashClear();
  while (MapReadLine()) {
    Parse();
    if (rec[LINE_KIND] == K_CHUNK) {
      chunk_line = doc.lines;
      ++doc.chunks;
    }
    else if (rec[LINE_KIND] == K_CHUNK_END) chunk_line = NO_STRING;
    else if (rec[LINE_KIND] == K_MAP_REVISION) doc.revision = doc.lines;
    Store();
    doc.eol = ended;
  }
  doc.crlf = crs && crs == number - !doc.eol; // (every line that ended)
  number = 0;
}

// what MAPVIEW.MOD asked for (m->state): see the top
unsigned char ModuleMain(MapContext* context) {
  unsigned char* d;
  unsigned char i;
  m = context;
  m->run = 0;
  if (m->state == MAP_LARGE || (m->state == MAP_BUILT && (m->result || m->status))) return Report();
  if (m->state >= MAP_REBUILD && m->state != MAP_REVERT) {
    if (m->v2) { // the image again (the stamps read again), or saved
      m->run = m->state == MAP_REBUILD ? MAP_IMAGE : MAP_SAVER;
      return MAP_RUN;
    }
    if (m->state == MAP_REBUILD) { // the key and tileset from the cache
      m->state = MAP_NEW;
      FromKey();
      return Wrapper();
    }
    Say(S_MAP_READ_ONLY, S_MAP_READ_ONLY2);
    m->state = MAP_RESUME;
    m->kept = 0;
    return MAP_RUN;
  }
  ModBox(Str(S_MAP_READING));
  key[0] = 'F'; key[1] = 'P'; key[2] = 'M'; key[3] = 'C'; key[4] = KEY_VERSION;
  if (m->state <= MAP_BUILT) { // (MAP_BUILT: ASM.MOD's build had the editor's state, mapview.h)
    for (i = 0; i < sizeof(m->view); ++i) m->view[i] = 0;
    m->cursor[0] = TB_COLS / 2; // the editor's: the cursor mid view, A selecting, the tileset's first tile
    m->cursor[1] = TB_ROWS / 2;
    m->tool = MAP_TOOL_SELECT;
    m->tile = 128;
    m->pal = m->stamp = m->extra = m->overlay = m->page = 0;
    m->coll = 1; // (SOLID)
  }
  if (m->state != MAP_BUILT) TilesPath(); // (REVERT's too: statics don't last between runs)
  if (m->run) return MAP_RUN;
  m->anchor[0] = m->pick = MAP_NONE; // (REVERT: edits let go)
  m->request = m->dirty = m->leave = 0;
  if (m->state != MAP_BUILT) Entry();
  if (!m->v2) {
    if (!Cached()) {
      if (m->state == MAP_BUILT) { // built, but not readable
        m->result = 0xFF;
        return Report();
      }
      return Wrapper();
    }
    Tiles();
    m->state = MAP_PARSED;
    m->kept = 0;
    return MAP_RUN;
  }
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = 0;
  ReadMap();
  if (m->state == MAP_TEMPLATE) doc.changed = m->dirty = 1; // (not the file's till it's saved)
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  Tiles(); // (MapLoad's file read into MAP_CHK: past the tiles)
  m->run = MAP_IMAGE;
  return MAP_RUN;
}
