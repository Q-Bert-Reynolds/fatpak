// MAPSAVE: writes the map editor's document (lib/mapdoc.h) as a v2 .gbmap (notes/MAP_EDITOR.md): FILE > SAVE
// and SAVE AS. Run by the browser's ViewMap when MAPVIEW.MOD asks (MAP_RUN with MAP_SAVER), with the map's
// folder as module_dir and the map open (FileViewOpen), it returns MAP_RUN with run 0 for MAPVIEW.MOD and
// state MAP_RESUME, after a box saying how it went.
//
// Each line is written as MAPLOAD.MOD read it: lines it kept as they were, records in map_format.inc's
// layout (two spaces, the macro, padded for objects and palettes, its fields joined by ", ", an area's
// ENCOUNTER levels lined up after the longest species (Unity's export pads them the same), a palette's
// colours by "," in threes, " ;" and the comment), the file's line ends (LF or CR LF, the last line's too).
// A map nothing changed in comes out as it was read, but MAP_REVISION, which every save raises, and a TEXT
// collision's number (MAPEDIT.MOD's), written as the TEXT's constant (MAP_<MAP>_TEXT_<NAME>) where there's one.
//
// The text goes to <name>.tmp beside the map (ModStream, the host's scratch WRAM: the stream, paths and a
// buffer), then <name>.bak is removed, the map renamed <name>.bak and the .tmp renamed to the map. A save
// that fails removes the .tmp and leaves the map and the document as they were. SAVE refuses when the map's
// directory entry (time, date, size) isn't what it was when it was read or last saved: something else
// changed it. SAVE AS saves under MAP_SAVE_NAME, and from then on the map is that file (the name in the
// host's path, which m->name points into).
#include "../build/modules/sdk.h"
#include "lib/mapdoc.h"
#include "lib/stream.h"
#include "lib/text.h"
#include "mapview.h"
#ifndef HOST_TEST
#include "../src/fatfs/lib/ff.h"
#endif

#define DATA_SIZE 400 // the scratch after the stream: two paths, or the text being written

static MapContext* m;
static MapDoc doc;
static ModuleStream* s; // the host's scratch
static char* data;
static unsigned int fill; // bytes in data waiting to be written
static unsigned char result; // the first failure (FRESULT; 0xFF: the card's full)
static unsigned char rec[MAP_LINE_SIZE];
static const char* target; // the name it's saved under
static char text[48]; // a box's lines

static unsigned int Field(unsigned char i) { return rec[LINE_FIELDS + (i << 1)] | (unsigned int)rec[LINE_FIELDS + (i << 1) + 1] << 8; }
static unsigned char IsString(unsigned char i) { return (unsigned char)((i < 8 ? rec[LINE_STRINGS] >> i : rec[LINE_STRINGS + 1] >> (i - 8)) & 1); }

// --- Writing ----------------------------------------------------------------------------------------

static void Flush(void) {
  if (!fill || result) {
    fill = 0;
    return;
  }
  s->data = data;
  s->count = fill;
  if (!(result = ModStream(STREAM_WRITE, s)) && s->done != fill) result = 0xFF; // (a short write: full)
  fill = 0;
}
static void Emit(char c) {
  data[fill++] = c;
  if (fill == DATA_SIZE) Flush();
}
static void EmitText(const char* t) {
  while (*t) Emit(*t++);
}
static void EmitString(unsigned int ref) {
  unsigned char c;
  while ((c = MapStrByte(ref++))) Emit(c);
}
static void EmitNumber(unsigned int n) {
  char digits[6];
  *PutNumber(digits, n) = 0;
  EmitText(digits);
}

static unsigned char StrLength(unsigned int ref) {
  unsigned char n = 0;
  while (MapStrByte(ref++)) ++n;
  return n;
}

// the longest species name in line i's run of ENCOUNTER lines (its area's), which each one's level lines up after
static unsigned char Widest(unsigned int i) {
  unsigned char w = 0, l, *p;
  unsigned int ref;
  while (i && MapLine(i - 1)[LINE_KIND] == K_ENCOUNTER) --i;
  for (; i < doc.lines; ++i) {
    p = MapLine(i);
    if (p[LINE_KIND] != K_ENCOUNTER) break;
    if (!(p[LINE_STRINGS] & 1)) continue; // (a number: not padded)
    ref = p[LINE_FIELDS] | (unsigned int)p[LINE_FIELDS + 1] << 8; // (before StrLength moves the window)
    l = StrLength(ref);
    if (l > w) w = l;
  }
  return w;
}

// the NUL separated list's nth name
static const char* Nth(const char* list, unsigned char n) {
  while (n--) while (*list++);
  return list;
}

// the kth TEXT's constant (MAP_<MAP>_TEXT_<NAME>, as Unity writes it, from MAP_BEGIN's name in capitals and
// the TEXT's): 0 if there's no such TEXT
static unsigned int Name(unsigned char* p) { return p[LINE_STRINGS] & 1 ? p[LINE_FIELDS] | (unsigned int)p[LINE_FIELDS + 1] << 8 : NO_STRING; }
static unsigned char EmitTextName(unsigned char k) {
  unsigned int i, map = NO_STRING, text = NO_STRING;
  unsigned char n = 0, c, *p;
  for (i = 0; i < doc.lines; ++i) {
    p = MapLine(i);
    if (p[LINE_KIND] == K_MAP_BEGIN) map = Name(p);
    else if (p[LINE_KIND] == K_TEXT) {
      if (n == k) text = Name(p);
      ++n;
    }
  }
  if (map == NO_STRING || text == NO_STRING) return 0;
  EmitText("MAP_");
  while ((c = MapStrByte(map++))) Emit((unsigned char)(c - 'a') < 26 ? c - ('a' - 'A') : c);
  EmitText("_TEXT_");
  EmitString(text);
  return 1;
}

// line i as text, and its line end unless it's the last line and the file's had none
static void EmitLine(unsigned int i) {
  unsigned char kind, k, n, pad, group = 0;
  const char* name;
  unsigned char* from = MapLine(i);
  for (k = 0; k < MAP_LINE_SIZE; ++k) rec[k] = from[k];
  kind = rec[LINE_KIND];
  n = rec[LINE_ARGS];
  if (kind <= K_UNKNOWN) EmitString(Field(0));
  else if (kind != K_BLANK) {
    EmitText("  ");
    EmitText(name = Nth(map_kind_names, kind - K_MAP_BEGIN));
    if (n) {
      for (pad = KIND_PAD(kind); *name; ++name) if (pad) --pad;
      while (pad--) Emit(' ');
      Emit(' ');
    }
    for (k = 0; k < n; ++k) {
      if (k) {
        Emit(',');
        if (k == 1 && kind == K_ENCOUNTER && IsString(0)) // NUM_PIDGE,    3 under NUM_RAT_TAIL, 3
          for (pad = Widest(i) - StrLength(Field(0)); pad; --pad) Emit(' ');
        if (kind != K_BG_PALETTE && kind != K_SPRITE_PALETTE) Emit(' ');
        else if (++group == 3) {
          Emit(' ');
          group = 0;
        }
      }
      if (kind >= K_OBJ && !k) EmitText(Nth(map_collision_names, (unsigned char)Field(0)));
      else if (IsString(k)) EmitString(Field(k));
      else if (kind >= K_OBJ && k + 1 == (map_kind_args[kind - K_MAP_BEGIN] & 15) && Field(0) == COLLISION_TEXT &&
               EmitTextName((unsigned char)Field(k))); // (a TEXT's number, as MAPEDIT.MOD writes it: its constant)
      else EmitNumber(Field(k) + (kind == K_MAP_REVISION)); // (the revision this save writes)
    }
    if ((rec[LINE_COMMENT] & rec[LINE_COMMENT + 1]) != 0xFF) {
      EmitText(" ;");
      EmitString(rec[LINE_COMMENT] | (unsigned int)rec[LINE_COMMENT + 1] << 8);
    }
  }
  if (i + 1 != doc.lines || doc.eol) {
    if (doc.crlf) Emit('\r');
    Emit('\n');
  }
}

// --- The files ----------------------------------------------------------------------------------------

// dir/name and then suffix (if any) into to
static char* Path(char* to, const char* name, const char* suffix) {
  char* end = PutText(PutText(PutText(to, m->dir), "/"), name);
  if (suffix) end = PutText(end, suffix);
  *end = 0;
  return end + 1;
}

#ifndef HOST_TEST
// the file f's directory entry (time, date, size) into to (8 bytes); 0 if it was read
static unsigned char EntryOf(FIL* f, unsigned char* to) {
  FATFS* fs = (FATFS*)(unsigned short)ModStat(MODULE_STAT_FS);
  unsigned char i, *e;
  if (ModSector(f->dir_sect, MAP_CHK)) return 1;
  Window(MAP_CHK);
  e = WINDOW + (unsigned short)(f->dir_ptr - fs->win) + 22;
  for (i = 0; i < 4; ++i) to[i] = e[i];
  for (i = 0; i < 4; ++i) to[4 + i] = e[6 + i];
  return 0;
}
#endif

// the document to target (beside the map): written to target.tmp, then that renamed to target, the old one
// kept as target.bak
static void Save(void) {
  unsigned int i;
  char* second;
  ModuleStream* scratch; // (WRAM, the stack: ModStream's page is at $A000 while it runs, not this module's)
  ModStream(STREAM_SCRATCH, &scratch);
  s = scratch;
  data = (char*)(s + 1);
  s->data = data;
  Path(data, target, ".tmp");
  result = fill = 0;
  if ((result = ModStream(STREAM_REPLACE_OPEN, s))) return;
  for (i = 0; i < doc.lines && !result; ++i) EmitLine(i);
  Flush();
  i = ModStream(STREAM_CLOSE, s);
  if (!result) result = (unsigned char)i;
  s->data = data;
  second = Path(data, target, ".tmp"); // (data: the .tmp, then the other name)
  if (result) {
    ModStream(STREAM_UNLINK, s); // abandoned
    return;
  }
  Path(second, target, ".bak");
  s->data = second;
  ModStream(STREAM_UNLINK, s); // (an old .bak; none is fine)
  Path(data, target, 0);
  StreamRenameTo(s, second);
  s->data = data;
  i = ModStream(STREAM_RENAME, s); // the map to .bak (a new name has none to keep)
  if (i && i != 4) { // (FR_NO_FILE)
    result = (unsigned char)i;
    Path(data, target, ".tmp");
    s->data = data;
    ModStream(STREAM_UNLINK, s);
    return;
  }
  Path(second, target, 0);
  Path(data, target, ".tmp");
  StreamRenameTo(s, second);
  s->data = data;
  if ((result = ModStream(STREAM_RENAME, s))) { // the .tmp to the map: else the .bak back, the .tmp gone
    ModStream(STREAM_UNLINK, s);
    Path(second, target, 0);
    Path(data, target, ".bak");
    StreamRenameTo(s, second);
    s->data = data;
    ModStream(STREAM_RENAME, s);
    return;
  }
#ifndef HOST_TEST
  Path(data, target, 0); // the saved map's entry, for the next SAVE's check
  s->data = data;
  if (!ModStream(STREAM_READ_OPEN, s)) {
    EntryOf((FIL*)s->handle, doc.entry);
    ModStream(STREAM_CLOSE, s);
  }
#endif
}

// a box of id's line (S_SD_ERROR_N: with result), and line two (if not 0), until a key (ModMenu's lines,
// BOX_STRIDE apart: ModBox keeps only 19 characters in all)
static void Say(unsigned int id, unsigned int two) {
  if (id == S_SD_ERROR_N) ModString(PutNumber(ModString(text, S_PART(S_SD_ERROR_N, 0)), result), S_PART(S_SD_ERROR_N, 1));
  else ModString(text, id);
  if (two) ModString(text + BOX_STRIDE, two);
  ModMenu(text, two ? 2 : 1, 0xFF);
  while (!ModKey());
  ModHideBox();
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char i, *d, as, leave;
  const char* a;
  const char* b;
#ifndef HOST_TEST
  unsigned char entry[8];
#endif
  m = context;
  as = m->state == MAP_SAVE_AS;
  m->run = 0;
  m->kept = 0; // (its boxes cover the map)
  m->state = MAP_RESUME;
  leave = m->leave; // (MAPTOOL.MOD's SAVE when leaving with edits: gone if it saved, else kept on)
  m->leave = 0;
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  if (doc.magic[0] != 'M' || doc.magic[1] != '2') return MAP_RUN;
  target = as ? MAP_SAVE_NAME(m) : m->name;
  for (a = target, b = m->name; *a && *a == *b; ++a, ++b);
  if (*a == *b) as = 0; // (SAVE AS its own name: SAVE)
#ifndef HOST_TEST
  // SAVE: the map as it was read or last saved? (the host's file is the map, open again after the menu)
  if (!as && !EntryOf((FIL*)(unsigned short)ModStat(MODULE_STAT_FILE), entry))
    for (i = 0; i < 8; ++i) if (entry[i] != doc.entry[i]) {
      Say(S_MAP_CHANGED, S_MAP_CHANGED2);
      return MAP_RUN;
    }
#endif
  ModBox(Str(S_MAP_SAVING));
  Save();
  if (result) {
    Say(result == 0xFF ? S_DISK_FULL : S_SD_ERROR_N, 0);
    return MAP_RUN;
  }
  if (doc.revision != NO_STRING) { // the revision it wrote
    d = MapLine(doc.revision) + LINE_FIELDS;
    if (!(d[-LINE_FIELDS + LINE_STRINGS] & 1) && !++d[0]) ++d[1];
  }
  if (as) for (a = target, d = (unsigned char*)m->name; (*d++ = *a++) != 0;); // from now on the map is that file
  doc.undos = doc.redos = doc.changed = m->dirty = 0; // (the edits are the file's now)
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  Say(S_SAVED, 0);
  if (leave) {
    m->leave = leave;
    return 0; // (the host carries the menu's choice out)
  }
  return MAP_RUN;
}
