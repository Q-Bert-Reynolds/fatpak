// MAPLOAD: reads a v2 .gbmap (beisbolgb's src/map_format.inc) into the map editor's document (lib/mapdoc.h),
// for MAPIMG.MOD to build the image MAPVIEW.MOD draws (notes/MAP_EDITOR.md). Run by the browser's ViewMap
// when MAPVIEW.MOD asks (MAP_RUN with MAP_LOAD: a new map, or REVERT), with the map's folder as module_dir and
// the map open (its directory entry, for SAVE's check), it returns MAP_RUN with run MAP_IMAGE.
//
// The map is read whole into PSRAM (ModLoad, into MAP_CHK: drawn chunks are drawn again after) and each line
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

// the map from the host's file: its directory entry (time, date and size), then the file read whole into
// the document, line by line
static void ReadMap(void) {
#ifndef HOST_TEST
  unsigned char i;
  FIL* f = (FIL*)(unsigned short)ModStat(MODULE_STAT_FILE);
  FATFS* fs = (FATFS*)(unsigned short)ModStat(MODULE_STAT_FS);
  unsigned char* e;
  if (!ModSector(f->dir_sect, MAP_TIL)) { // (the tiles' blocks: MAPVIEW.MOD reads them after)
    Window(MAP_TIL);
    e = WINDOW + (unsigned short)(f->dir_ptr - fs->win) + 22;
    for (i = 0; i < 4; ++i) doc.entry[i] = e[i]; // time, date
    for (i = 0; i < 4; ++i) doc.entry[4 + i] = e[6 + i]; // size
  }
#endif
  if (MapLoad(m->name)) Fail(S_MAP_UNREADABLE);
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

unsigned char ModuleMain(MapContext* context) {
  unsigned char* d;
  unsigned char i;
  m = context;
  ModBox(Str(S_MAP_READING));
  if (m->state == MAP_NEW) for (i = 0; i < sizeof(m->view); ++i) m->view[i] = 0;
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = 0;
  ReadMap();
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  m->run = MAP_IMAGE;
  return MAP_RUN;
}
