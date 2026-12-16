// MAPDOOR: the map editor's door box (notes/MAP_EDITOR.md, milestone 7), run by the browser's ViewMap when
// MAPCHUNK.MOD's Doors line asks (MAP_RUN with MAP_DOOR), with a v2 map's document (lib/mapdoc.h) in PSRAM.
// A door is a DOOR record (map_format.inc's DOOR map, chunk, x, y, direction): where the player arrives
// through a DOOR collision whose number is its place among the map's DOOR lines. The box's lines:
// - Door: which, Left and Right going round the map's doors (named by their comments) and New door;
// - Map: this map (its constant from its MAP_BEGIN), or another .gbmap in its folder (its constant MAP_<NAME>
//   from the file's name, as the new map's template and Beisbol's maps have it);
// - Chunk: one of that map's chunks (this one's from the document, so new chunks too; another's from its file);
// - X, Y: the tile it arrives at (0-31), Facing: left, right, up or down (MAP_AVATAR_*).
// A sets the door (a new one added after the last DOOR line, its comment the chunk's name) and makes it the
// collision tool's door (MapContext.coll DOOR, extra its number); B or Start lets it go. The image is built
// again (MAP_RUN with run MAP_IMAGE); like MAPCHUNK.MOD's, these edits aren't undone (MapDoc.changed).
#include "../build/modules/sdk.h"
#include "../src/fatfs/file_api.h"
#include "lib/mapdoc.h"
#include "lib/stream.h"
#include "lib/text.h"
#include "mapview.h"

#define ROWS 6
#define R_DOOR 0
#define R_MAP 1
#define R_CHUNK 2
#define R_X 3
#define R_Y 4
#define R_FACING 5
#define WIDTH (BOX_STRIDE - 1)
#define MAX_MAPS 16
#define MAP_LEN 24
#define MAX_DOORS 64
#define NAMES MAP_CHK          // the chosen map's chunk names, NAME_SIZE bytes each
#define NAME_SIZE 64
#define MAX_NAMES 128
#define TEXT (MAP_CHK + 16)    // another map's text, read whole (MAPVIEW.MOD draws its chunks again after)
#define TEXT_BLOCKS 200
#define F_MAP 0                // DOOR's fields
#define F_CHUNK 1
#define F_X 2
#define F_Y 3
#define F_DIR 4

static MapContext* m;
static MapDoc doc;
static char maps[MAX_MAPS][MAP_LEN]; // .gbmap names without it: this map's first
static unsigned char nmaps, ndoors, names, loaded;
static unsigned int door_at[MAX_DOORS], doors_line; // each DOOR line; the DOORS line
static unsigned char rec[MAP_LINE_SIZE], line_buf[MAP_LINE_SIZE]; // the door's record as it'll be
static unsigned char k, map_i, chunk_i, x, y, dir; // the box's values (map_i, chunk_i MAP_NONE: as the field is)
static char lines[ROWS * BOX_STRIDE];
static char sym[96];

static void LineGet(unsigned int i, unsigned char* to) {
  unsigned char n, *p = MapLine(i);
  for (n = 0; n < MAP_LINE_SIZE; ++n) to[n] = p[n];
}
static void LineSet(unsigned int i, const unsigned char* from) {
  unsigned char n, *p = MapLine(i);
  for (n = 0; n < MAP_LINE_SIZE; ++n) p[n] = from[n];
}
static unsigned int Field(const unsigned char* r, unsigned char i) {
  return r[LINE_FIELDS + (i << 1)] | (unsigned int)r[LINE_FIELDS + (i << 1) + 1] << 8;
}
static unsigned char IsString(const unsigned char* r, unsigned char i) { return (r[LINE_STRINGS + (i >> 3)] >> (i & 7)) & 1; }
static void SetField(unsigned char* r, unsigned char i, unsigned int v, unsigned char string) {
  r[LINE_FIELDS + (i << 1)] = (unsigned char)v;
  r[LINE_FIELDS + (i << 1) + 1] = v >> 8;
  if (string) r[LINE_STRINGS + (i >> 3)] |= 1 << (i & 7);
  else r[LINE_STRINGS + (i >> 3)] &= ~(1 << (i & 7));
}

// the string at ref into to (NUL ended, at most n - 1 characters), its end
static char* GetRef(char* to, unsigned int ref, unsigned char n) {
  unsigned char ch;
  while (--n && (ch = MapStrByte(ref++)) != 0) *to++ = ch;
  *to = 0;
  return to;
}
static unsigned char Same(const char* a, const char* b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}
// a string added to the document's (after a hash chain's link, none), its ref; NO_STRING if there's no room
static unsigned int AddString(const char* s) {
  unsigned int at = doc.strings, ref = at + 2;
  unsigned char n = 0;
  while (s[n]) ++n;
  if (at + n + 3 > MAP_STR_MAX) return NO_STRING;
  doc.strings = ref + n + 1;
  for (n = 0; at < doc.strings; ++at, ++n) {
    Window(MAP_STR + (at >> 9));
    WINDOW[at & 511] = at < ref ? 0xFF : s[n - 2];
  }
  return ref;
}

// --- Maps and their chunks ------------------------------------------------------------------------------------

// a .gbmap's name without it into to: 0 if it isn't one
static unsigned char Base(char* to, const char* name) {
  static const char ext[] = ".gbmap";
  unsigned char n = 0, i;
  while (name[n]) ++n;
  if (n < 7 || n - 6 >= MAP_LEN) return 0;
  for (i = 0; i < 6; ++i) if ((name[n - 6 + i] | 0x20) != ext[i]) return 0;
  for (i = 0; i < n - 6; ++i) to[i] = name[i];
  to[i] = 0;
  return 1;
}
// map i's constant (MAP_ and its name in capitals, a label's characters) into sym, its end
static char* Const(unsigned char i) {
  const char* s = maps[i];
  char ch, *to = PutText(sym, "MAP_");
  while ((ch = *s++) != 0)
    *to++ = (unsigned char)(ch - 'a') < 26 ? ch - ('a' - 'A') : (unsigned char)(ch - 'A') < 26 || (unsigned char)(ch - '0') < 10 ? ch : '_';
  *to = 0;
  return to;
}

// this map (its MAP_BEGIN's name: SAVE AS doesn't change it), then the .gbmap files beside it but its own and
// one named as it (the copy SAVE AS left: the same constant) (FS_DIR_*: the host's WRAM scratch for the entry)
static void ListMaps(void) {
  FileEntry* e; // (WRAM, the stack: ModStream's page is at $A000 while it runs)
  unsigned int a;
  unsigned char* p;
  ModStream(STREAM_SCRATCH, &e);
  Base(maps[0], m->name);
  Base(sym, m->name); // (its file, not listed again)
  for (a = 0; a < doc.lines; ++a) {
    p = MapLine(a);
    if (p[LINE_KIND] == K_MAP_BEGIN && IsString(p, 0)) {
      GetRef(maps[0], Field(p, 0), MAP_LEN);
      break;
    }
  }
  nmaps = 1;
  if (ModDirectory(FS_DIR_OPEN, m->dir, 0)) return;
  while (nmaps < MAX_MAPS && !ModDirectory(FS_DIR_NEXT, 0, e) && e->name[0])
    if (!e->dir && Base(maps[nmaps], e->name) && !Same(maps[nmaps], sym) && !Same(maps[nmaps], maps[0])) ++nmaps;
  ModDirectory(FS_DIR_CLOSE, 0, 0);
}

static unsigned char* NameAt(unsigned char i) {
  Window(NAMES + (i >> 3));
  return WINDOW + ((i & 7) << 6);
}
static void PutName(const char* s, unsigned char n) {
  unsigned char* p = NameAt(names++);
  if (n > NAME_SIZE - 1) n = NAME_SIZE - 1;
  while (n--) *p++ = *s++;
  *p = 0;
}
// map i's chunk names into NAMES (names): this map's from the document, another's from its file's CHUNK lines
static void LoadNames(unsigned char i) {
  ModuleLoad load;
  unsigned int a, blk, off, eblk, eoff;
  unsigned char n, ch, at, *p;
  if (i == loaded) return;
  loaded = i;
  names = 0;
  if (!i) {
    for (a = 0; a < doc.lines && names < MAX_NAMES; ++a) {
      p = MapLine(a);
      if (p[LINE_KIND] != K_CHUNK || !IsString(p, 0)) continue;
      GetRef(sym, Field(p, 0), NAME_SIZE);
      for (n = 0; sym[n]; ++n);
      PutName(sym, n);
    }
    return;
  }
  load.block = TEXT;
  load.blocks = TEXT_BLOCKS;
  *PutText(PutText(sym, maps[i]), ".gbmap") = 0;
  if (ModLoad(sym, &load)) return;
  eblk = (unsigned int)(load.size >> 9);
  eoff = (unsigned int)load.size & 511;
  for (blk = off = 0; (blk != eblk || off != eoff) && names < MAX_NAMES; ) { // each line: "  CHUNK NAME, ..."
    for (at = 0; blk != eblk || off != eoff; ) {
      Window(TEXT + blk);
      ch = WINDOW[off];
      if (++off == 512) {
        off = 0;
        ++blk;
      }
      if (ch == '\n') break;
      if (at < sizeof(sym) - 1) sym[at++] = ch;
    }
    sym[at] = 0;
    for (at = 0; sym[at] == ' ' || sym[at] == '\t'; ++at);
    if (sym[at] != 'C' || sym[at + 1] != 'H' || sym[at + 2] != 'U' || sym[at + 3] != 'N' || sym[at + 4] != 'K' || sym[at + 5] != ' ') continue;
    for (at += 6; sym[at] == ' '; ++at);
    for (n = 0; sym[at + n] && sym[at + n] != ',' && sym[at + n] != ' ' && sym[at + n] != ';'; ++n);
    PutName(sym + at, n);
  }
}

// --- The door -------------------------------------------------------------------------------------------------

// door k's values into the box (the new one's: this map, its first chunk, 16, 16, facing down)
static void Open(void) {
  unsigned char i, *q;
  char* end;
  map_i = chunk_i = 0;
  x = y = 16;
  dir = 192;
  if (k == ndoors) {
    for (i = 0; i < MAP_LINE_SIZE; ++i) rec[i] = 0;
    rec[LINE_KIND] = K_DOOR;
    rec[LINE_ARGS] = 5;
    rec[LINE_COMMENT] = rec[LINE_COMMENT + 1] = 0xFF;
    LoadNames(0);
    return;
  }
  LineGet(door_at[k], rec);
  x = (unsigned char)Field(rec, F_X);
  y = (unsigned char)Field(rec, F_Y);
  dir = (unsigned char)Field(rec, F_DIR);
  map_i = chunk_i = MAP_NONE;
  if (!IsString(rec, F_MAP) || !IsString(rec, F_CHUNK)) return;
  GetRef(lines, Field(rec, F_MAP), BOX_STRIDE * 2); // (lines: scratch till Draw)
  for (i = 0; i < nmaps; ++i) {
    Const(i);
    if (Same(sym, lines)) map_i = i;
  }
  if (map_i == MAP_NONE) return;
  LoadNames(map_i);
  end = PutText(Const(map_i), "_CHUNK_"); // the chunk's constant's start: its name after it
  *end = 0;
  GetRef(lines, Field(rec, F_CHUNK), BOX_STRIDE * 4);
  for (i = 0; sym[i] && sym[i] == lines[i]; ++i);
  if (sym[i]) return;
  for (i = 0; i < names; ++i) {
    q = NameAt(i);
    if (Same((char*)q, lines + (end - sym))) chunk_i = i;
  }
}

// --- The box --------------------------------------------------------------------------------------------------

static char* PutLimited(char* to, const char* s, const char* lim) {
  while (to < lim && *s) *to++ = *s++;
  return to;
}
static char* PutField(char* to, unsigned char i, const char* lim) {
  if (!IsString(rec, i)) return PutNumber(to, Field(rec, i));
  GetRef(sym, Field(rec, i), sizeof(sym));
  return PutLimited(to, sym, lim);
}
static void Draw(unsigned char sel) {
  unsigned char r;
  char *end, *lim;
  for (r = 0; r < ROWS; ++r) {
    end = lines + r * BOX_STRIDE;
    lim = end + WIDTH;
    *end++ = ' ';
    if (r == R_DOOR && k == ndoors) end = ModString(end, S_MAP_DOOR_NEW);
    else {
      end = ModString(end, S_MAP_DOOR_DOOR + r);
      *end++ = ' ';
      if (r == R_DOOR) {
        end = PutNumber(end, k);
        if ((rec[LINE_COMMENT] & rec[LINE_COMMENT + 1]) != 0xFF) {
          GetRef(sym, rec[LINE_COMMENT] | (unsigned int)rec[LINE_COMMENT + 1] << 8, sizeof(sym));
          end = PutLimited(PutText(end, " "), sym, lim);
        }
      }
      else if (r == R_MAP) end = map_i == MAP_NONE ? PutField(end, F_MAP, lim) : PutLimited(end, maps[map_i], lim);
      else if (r == R_CHUNK) end = chunk_i == MAP_NONE ? PutField(end, F_CHUNK, lim) : PutLimited(end, (char*)NameAt(chunk_i), lim);
      else if (r == R_X) end = PutNumber(end, x);
      else if (r == R_Y) end = PutNumber(end, y);
      else if (!(dir & 63)) end = ModString(end, S_MAP_DOOR_LEFT + (dir >> 6));
      else end = PutNumber(end, dir);
    }
    if (end > lim) end = lim;
    *end = 0;
  }
  ModMenu(lines, ROWS, sel);
}

static unsigned char Key(void) {
  unsigned char key;
  do key = ModKey(); while (!key);
  return key;
}

// n's next (or back: previous) value of count, round
static unsigned char Step(unsigned char n, unsigned char count, unsigned char back) {
  if (n >= count) return 0;
  return back ? (n ? n - 1 : count - 1) : (n + 1 >= count ? 0 : n + 1);
}

// the box's values into the door's line (a new one added after the last DOOR line): 1 if done, 0 (said) if
// there was no room
static unsigned char Apply(void) {
  unsigned int ref, at, i;
  char* end;
  if (map_i != MAP_NONE) {
    Const(map_i);
    if ((ref = AddString(sym)) == NO_STRING) return 0;
    SetField(rec, F_MAP, ref, 1);
    if (chunk_i != MAP_NONE) {
      end = PutText(Const(map_i), "_CHUNK_");
      PutLimited(end, (char*)NameAt(chunk_i), sym + sizeof(sym) - 1)[0] = 0;
      if ((ref = AddString(sym)) == NO_STRING) return 0;
      SetField(rec, F_CHUNK, ref, 1);
      if (k == ndoors) {
        if ((ref = AddString(end)) == NO_STRING) return 0; // (its comment: Unity's object name; sym's copy, as
        // AddString moves the window NameAt's is in)
        rec[LINE_COMMENT] = (unsigned char)ref;
        rec[LINE_COMMENT + 1] = ref >> 8;
      }
    }
  }
  SetField(rec, F_X, x, 0);
  SetField(rec, F_Y, y, 0);
  SetField(rec, F_DIR, dir, 0);
  if (k < ndoors) {
    LineSet(door_at[k], rec);
    return 1;
  }
  if (doc.lines == MAP_LINES_MAX || doors_line == NO_STRING || (map_i == MAP_NONE || chunk_i == MAP_NONE)) return 0;
  at = (ndoors ? door_at[ndoors - 1] : doors_line) + 1;
  for (i = doc.lines; i > at; ) {
    --i;
    LineGet(i, line_buf);
    LineSet(i + 1, line_buf);
  }
  ++doc.lines;
  LineSet(at, rec);
  return 1;
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char i, *d, key, sel = R_DOOR, back;
  unsigned int a;
  m = context;
  m->run = 0;
  m->state = MAP_RESUME;
  m->kept = 0;
  m->request = 0;
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  ndoors = 0;
  doors_line = NO_STRING;
  for (a = 0; a < doc.lines; ++a) {
    i = MapLine(a)[LINE_KIND];
    if (i == K_DOORS) doors_line = a;
    else if (i == K_DOOR && ndoors < MAX_DOORS) door_at[ndoors++] = a;
  }
  loaded = MAP_NONE;
  ListMaps();
  k = m->coll == COLLISION_DOOR && m->extra < ndoors ? m->extra : ndoors; // (the panel's door, else a new one)
  Open();
  ModBackground(0, 0); // (the text back for the box)
  ModText(MOD_STATUS, 1, Str(S_CLOCK_HINT));
  while (1) {
    Draw(sel);
    key = Key();
    back = key == KEY_LEFT;
    if (key == KEY_UP) sel = sel ? sel - 1 : R_FACING;
    else if (key == KEY_DOWN) sel = sel < R_FACING ? sel + 1 : R_DOOR;
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
      if (sel == R_DOOR) {
        k = Step(k, ndoors + 1, back);
        Open();
      }
      else if (sel == R_MAP) {
        map_i = Step(map_i, nmaps, back);
        LoadNames(map_i);
        chunk_i = 0;
      }
      else if (sel == R_CHUNK && map_i != MAP_NONE && names) chunk_i = Step(chunk_i, names, back);
      else if (sel == R_X) x = (x + (back ? 31 : 1)) & 31;
      else if (sel == R_Y) y = (y + (back ? 31 : 1)) & 31;
      else if (sel == R_FACING) dir = (dir & 0xC0) + (back ? 0xC0 : 0x40);
    }
    else if (key == KEY_ENTER) {
      if (Apply()) {
        m->coll = COLLISION_DOOR;
        m->extra = k;
        doc.changed = 1;
        m->dirty = 1;
        m->run = MAP_IMAGE;
      }
      else ModText(MOD_STATUS, 1, Str(S_MAP_TOO_MANY));
      break;
    }
    else if (key == KEY_BACKSPACE || key == KEY_MENU || key == KEY_ESCAPE) break;
  }
  ModHideBox();
  if (m->run) {
    Window(MAP_DOC);
    for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  }
  return MAP_RUN;
}
