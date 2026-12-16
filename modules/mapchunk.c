// MAPCHUNK: the map editor's chunk box (notes/MAP_EDITOR.md, milestone 7), run by the browser's ViewMap when
// MAPTOOL.MOD's Chunk button asks (MAP_RUN with MAP_CHUNK), with a v2 map's document (lib/mapdoc.h) and image
// (lib/mapobj.h) in PSRAM. A box for the cursor's chunk: its name, its default tile and palette, its links north,
// east, south and west (any chunk's name, itself where it isn't linked), and New chunk. Left and Right change
// the line's value, A sets them all (A on New chunk adds one first: linked to itself, this one's tile, palette
// and area, named CHUNK_<n>, which the links can then name), B or Start lets them go. Each link set to another
// chunk offers to link that one back (its opposite side to this chunk), or not: one way. The name's line goes
// round the map's chunks (Left, Right) and A on it moves the view there (a chunk only a door leads to is reached
// this way); A on Doors opens MAPDOOR.MOD's box (run MAP_DOOR). Both let this box's edits go.
//
// It changes the document's lines (the CHUNK line, a new chunk's four lines after the last CHUNK_END and its
// name in the strings, CHUNKS' count) and returns MAP_RUN with run MAP_IMAGE: MAPIMG.MOD builds the image again
// for MAPVIEW.MOD. These edits aren't undone (MAPEDIT.MOD's undo is objects'): MapDoc.changed keeps the map
// dirty till it's saved. Let go, it returns run 0 (MAPVIEW.MOD, the box gone: kept 0).
//
// MAPLOAD.MOD runs it too (state MAP_NEW) for an empty .gbmap: it writes a new map's template into MAPLOAD.MOD's
// buffer (MAP_CHK) for it to read (MAP_TEMPLATE) as if it were the file: MAP_BEGIN with the file's name (its
// tileset _<Name>Tiles, img/maps/<name>.tiles: blank till there's one), grey palettes, one chunk (CHUNK_0)
// linked to itself, the empty tables. The first SAVE writes it.
#include "../build/modules/sdk.h"
#include "lib/mapobj.h"
#include "lib/text.h"
#include "mapview.h"

#define ROWS 9      // the box's lines: the name, tile, palette, the four links, New chunk, Doors
#define R_TILE 1
#define R_PAL 2
#define R_LINK 3    // north, east, south, west (the CHUNK line's fields 4-7, the image's SIDE_* - 3)
#define R_NEW 7
#define R_DOORS 8   // MAPDOOR.MOD's box
#define F_LINK 4
#define MAX_CHUNKS 128 // (MAPIMG.MOD's)
#define WIDTH (BOX_STRIDE - 1)

static MapContext* m;
static MapDoc doc;
static unsigned int chunk_at[MAX_CHUNKS]; // each chunk's CHUNK line
static unsigned char c, count;            // the chunk in the box; the map's chunks
static unsigned char rec[MAP_LINE_SIZE];  // its CHUNK line's record, as it'll be
static unsigned char line_buf[MAP_LINE_SIZE];
static unsigned char link[4], was[4];     // its links as chunk numbers (MAP_NONE: not a chunk's name)
static unsigned char tile, pal, added;    // added: New chunk (number doc.chunks)
static char new_name[16];
static char lines[ROWS * BOX_STRIDE];

static void LineGet(unsigned int i, unsigned char* to) {
  unsigned char k, *p = MapLine(i);
  for (k = 0; k < MAP_LINE_SIZE; ++k) to[k] = p[k];
}
static void LineSet(unsigned int i, const unsigned char* from) {
  unsigned char k, *p = MapLine(i);
  for (k = 0; k < MAP_LINE_SIZE; ++k) p[k] = from[k];
}
static unsigned int Field(const unsigned char* r, unsigned char i) {
  return r[LINE_FIELDS + (i << 1)] | (unsigned int)r[LINE_FIELDS + (i << 1) + 1] << 8;
}
static unsigned char IsString(const unsigned char* r, unsigned char i) { return (r[LINE_STRINGS + (i >> 3)] >> (i & 7)) & 1; }
// field i of record r: a string's ref (string 1) or a number
static void SetField(unsigned char* r, unsigned char i, unsigned int v, unsigned char string) {
  r[LINE_FIELDS + (i << 1)] = (unsigned char)v;
  r[LINE_FIELDS + (i << 1) + 1] = v >> 8;
  if (string) r[LINE_STRINGS + (i >> 3)] |= 1 << (i & 7);
  else r[LINE_STRINGS + (i >> 3)] &= ~(1 << (i & 7));
}

// chunk k's name (its CHUNK line's field 0, a string's ref)
static unsigned int Name(unsigned char k) { return Field(MapLine(chunk_at[k]), 0); }

// the string at ref after to, no further than lim
static char* PutRef(char* to, unsigned int ref, const char* lim) {
  unsigned char ch;
  while (to < lim && (ch = MapStrByte(ref++)) != 0) *to++ = ch;
  return to;
}
static char* PutLimited(char* to, const char* s, const char* lim) {
  while (to < lim && *s) *to++ = *s++;
  return to;
}
// chunk k's name (the new one's, or MAP_NONE: what the link field i says) after to
static char* PutChunk(char* to, unsigned char k, unsigned char i, const char* lim) {
  if (k == MAP_NONE) {
    if (IsString(rec, i)) return PutRef(to, Field(rec, i), lim);
    return PutNumber(to, Field(rec, i));
  }
  if (k == doc.chunks) return PutLimited(to, new_name, lim);
  return PutRef(to, Name(k), lim);
}

// 1 if the string at ref is s
static unsigned char Same(unsigned int ref, const char* s) {
  unsigned char ch;
  do if ((ch = MapStrByte(ref++)) != (unsigned char)*s++) return 0; while (ch);
  return 1;
}

// --- The box --------------------------------------------------------------------------------------------------

static void Draw(unsigned char sel) {
  unsigned char r;
  char *end, *lim;
  for (r = 0; r < ROWS; ++r) {
    end = lines + r * BOX_STRIDE;
    lim = end + WIDTH;
    *end++ = ' ';
    if (!r) end = PutChunk(end, c, 0, lim);
    else if (r == R_DOORS) end = ModString(end, S_MAP_CHUNK_DOORS);
    else if (r == R_NEW) {
      end = ModString(end, S_MAP_CHUNK_NEW);
      if (added) end = PutLimited(PutText(end, ": "), new_name, lim);
    }
    else {
      end = ModString(end, S_MAP_CHUNK_TILE + r - 1);
      *end++ = ' ';
      if (r == R_TILE) end = PutNumber(end, tile);
      else if (r == R_PAL) end = PutNumber(end, pal);
      else end = PutChunk(end, link[r - R_LINK], F_LINK + r - R_LINK, lim);
    }
    if (end > lim) end = lim;
    *end = 0;
  }
  ModMenu(lines, ROWS, sel);
}

// the next key
static unsigned char Key(void) {
  unsigned char key;
  do key = ModKey(); while (!key);
  return key;
}

// link d set to another chunk: link it back? 1 if so (LINK BACK, else ONE WAY)
static unsigned char AskBack(unsigned char k) {
  unsigned char sel = 0, key;
  char* end = ModString(lines, S_MAP_CHUNK_BACK_Q);
  *PutChunk(end, k, 0, lines + 2 * BOX_STRIDE) = 0;
  ModText(MOD_STATUS, 1, lines);
  while (1) {
    ModString(lines, S_MAP_CHUNK_BACK);
    ModString(lines + BOX_STRIDE, S_MAP_CHUNK_ONE_WAY);
    ModMenu(lines, 2, sel);
    key = Key();
    if (key == KEY_UP || key == KEY_DOWN) sel ^= 1;
    else if (key == KEY_ENTER) return !sel;
    else if (key == KEY_BACKSPACE || key == KEY_MENU || key == KEY_ESCAPE) return 0;
  }
}

// --- The document ---------------------------------------------------------------------------------------------

// a string added to the document's (as MAPLOAD.MOD's: after a hash chain's link, none), its ref; NO_STRING if
// there's no room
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

// the new chunk's lines after the last CHUNK_END (a blank line, CHUNK, SPRITES, CHUNK_END: Unity's layout), its
// tile, palette and area this one's, linked to itself; CHUNKS' count one more. 0 if there's no room
static unsigned char AddChunk(void) {
  unsigned int i, at = NO_STRING, ref = AddString(new_name);
  unsigned char k, *p;
  if (ref == NO_STRING) return 0;
  for (i = 0; i < doc.lines; ++i) {
    p = MapLine(i);
    if (p[LINE_KIND] == K_CHUNK_END) at = i + 1;
    else if (p[LINE_KIND] == K_CHUNKS && !IsString(p, 0)) ++p[LINE_FIELDS]; // (fewer than 128: one byte)
  }
  if (at == NO_STRING) return 0;
  for (i = doc.lines; i > at; ) {
    --i;
    LineGet(i, line_buf);
    LineSet(i + 4, line_buf);
  }
  doc.lines += 4;
  for (k = 0; k < 4; ++k) {
    for (i = 0; i < MAP_LINE_SIZE; ++i) line_buf[i] = 0;
    line_buf[LINE_COMMENT] = line_buf[LINE_COMMENT + 1] = 0xFF;
    line_buf[LINE_KIND] = k == 0 ? K_BLANK : k == 1 ? K_CHUNK : k == 2 ? K_SPRITES : K_CHUNK_END;
    if (k == 1) {
      line_buf[LINE_ARGS] = 8;
      for (i = 0; i < 8; ++i)
        if (i && i < F_LINK) SetField(line_buf, i, Field(rec, i), IsString(rec, i));
        else SetField(line_buf, i, ref, 1);
      chunk_at[doc.chunks] = at + 1;
    }
    LineSet(at + k, line_buf);
  }
  ++doc.chunks;
  return 1;
}

// the box's values into the document: 1 if it changed, 0 (said) if there was no room
static unsigned char Apply(void) {
  unsigned char d, k, *p;
  unsigned int self;
  SetField(rec, R_TILE, tile, 0);
  SetField(rec, R_PAL, pal, 0);
  if (added && !AddChunk()) {
    ModText(MOD_STATUS, 1, Str(S_MAP_TOO_MANY));
    return 0;
  }
  for (d = 0; d < 4; ++d)
    if (link[d] != was[d]) SetField(rec, F_LINK + d, Name(link[d]), 1);
  LineSet(chunk_at[c], rec);
  self = Name(c);
  for (d = 0; d < 4; ++d) {
    k = link[d];
    if (k == was[d] || k == c) continue;
    p = MapLine(chunk_at[k]);
    if (IsString(p, F_LINK + (d ^ 2)) && Field(p, F_LINK + (d ^ 2)) == self) continue; // (already)
    if (!AskBack(k)) continue;
    p = MapLine(chunk_at[k]);
    SetField(p, F_LINK + (d ^ 2), self, 1);
  }
  return 1;
}

// the new chunk's name: CHUNK_<n>, the first n from the chunks' count that no chunk has
static void NewName(void) {
  unsigned char n = doc.chunks, k;
  do {
    *PutNumber(PutText(new_name, "CHUNK_"), n++) = 0;
    for (k = 0; k < doc.chunks && !Same(Name(k), new_name); ++k);
  } while (k < doc.chunks);
}

// --- A new map ------------------------------------------------------------------------------------------------

static unsigned int put_at;
static void Put(const char* s) {
  while (*s) {
    Window(MAP_CHK + (put_at >> 9));
    WINDOW[put_at & 511] = *s++;
    ++put_at;
  }
}
static void Template(void) {
  char name[24], ch;
  unsigned char i;
  for (i = 0; i < sizeof(name) - 1 && (ch = m->name[i]) != 0 && ch != '.'; ++i) // the file's name, a label's
    name[i] = (unsigned char)((ch | 0x20) - 'a') < 26 || (unsigned char)(ch - '0') < 10 ? ch : '_';
  name[i] = 0;
  put_at = 0;
  Put("INCLUDE \"src/map_format.inc\"\n\n  MAP_BEGIN ");
  Put(name);
  Put(", _");
  Put(name);
  Put("Tiles, _WorldSpritesTiles\n  MAP_REVISION 0\n\n");
  for (i = 0; i < 16; ++i)
    Put(i < 8 ? "  BG_PALETTE     31,31,31, 21,21,21, 10,10,10\n" : "  SPRITE_PALETTE 31,31,31, 21,21,21, 0,0,0\n");
  Put("\n  TEXTS\n\n  DOORS\n\n  CHUNKS 1\n\n  CHUNK CHUNK_0, 128, 0, 0, CHUNK_0, CHUNK_0, CHUNK_0, CHUNK_0\n"
      "  SPRITES\n  CHUNK_END\n\n  SCRIPTS\n\n  ITEMS\n\n  AREAS 0\n\n  TILE_ANIMS\n\n  MAP_END\n");
  m->result = (unsigned char)put_at;
  m->status = put_at >> 8;
  m->state = MAP_TEMPLATE;
  m->run = MAP_LOAD;
}

// chunk c's values into the box
static void Values(void) {
  unsigned char i, k;
  unsigned int a;
  LineGet(chunk_at[c], rec);
  tile = (unsigned char)Field(rec, R_TILE);
  pal = (unsigned char)Field(rec, R_PAL);
  for (i = 0; i < 4; ++i) {
    a = Field(rec, F_LINK + i);
    for (k = 0; k < count && !(IsString(rec, F_LINK + i) && Name(k) == a); ++k);
    link[i] = was[i] = k < count ? k : MAP_NONE;
  }
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char i, *d, key, sel = R_TILE, k, n, total;
  unsigned int a;
  m = context;
  if (m->state == MAP_NEW) {
    Template();
    return MAP_RUN;
  }
  m->run = 0;
  m->state = MAP_RESUME;
  m->kept = 0;
  m->request = 0;
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  for (a = 0, n = 0; a < doc.lines && n < MAX_CHUNKS; ++a)
    if (MapLine(a)[LINE_KIND] == K_CHUNK) chunk_at[n++] = a;
  c = m->view[0]; // the cursor's chunk (of the view's 2x2: MAPEDIT.MOD's At)
  if (m->cursor[1] >= 32) c = ObjNeighbour(c, SIDE_SOUTH);
  if (m->cursor[0] >= 32) c = ObjNeighbour(c, SIDE_EAST);
  if (c >= n) return MAP_RUN;
  count = n;
  Values();
  NewName();
  added = 0;
  ModBackground(0, 0); // (the text back for the box)
  ModText(MOD_STATUS, 1, Str(S_CLOCK_HINT));
  while (1) {
    Draw(sel);
    key = Key();
    total = doc.chunks + added;
    if (key == KEY_UP) sel = sel ? sel - 1 : R_DOORS;
    else if (key == KEY_DOWN) sel = sel < R_DOORS ? sel + 1 : 0;
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
      i = key == KEY_LEFT;
      if (!sel) { // another chunk (its edits let go)
        c = i ? (c ? c - 1 : count - 1) : (c + 1 >= count ? 0 : c + 1);
        Values();
      }
      else if (sel == R_TILE) tile = i ? tile - 1 : tile + 1;
      else if (sel == R_PAL) pal = (pal + (i ? 7 : 1)) & 7;
      else if (sel >= R_LINK && sel < R_NEW) {
        k = link[sel - R_LINK];
        if (k == MAP_NONE) k = c;
        k = i ? (k ? k - 1 : total - 1) : (k + 1 >= total ? 0 : k + 1);
        link[sel - R_LINK] = k;
      }
    }
    else if (key == KEY_ENTER) {
      if (!sel) { // the view to that chunk, the cursor mid view (its edits let go)
        for (i = 0; i < 7; ++i) m->view[i] = 0;
        m->view[0] = c;
        m->cursor[0] = TB_COLS / 2;
        m->cursor[1] = TB_ROWS / 2;
        m->pick = m->anchor[0] = MAP_NONE;
        break;
      }
      if (sel == R_DOORS) {
        m->run = MAP_DOOR;
        break;
      }
      if (sel == R_NEW && !added) {
        if (doc.chunks < MAX_CHUNKS && doc.lines + 4 <= MAP_LINES_MAX) added = 1;
        else ModText(MOD_STATUS, 1, Str(S_MAP_TOO_MANY));
      }
      else {
        if (Apply()) {
          doc.changed = 1;
          m->dirty = 1;
          m->run = MAP_IMAGE;
        }
        break;
      }
    }
    else if (key == KEY_BACKSPACE || key == KEY_MENU || key == KEY_ESCAPE) break;
  }
  ModHideBox();
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  return MAP_RUN;
}
