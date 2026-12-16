// MAPTOOL: the map editor's tool panel (notes/MAP_EDITOR.md), run by the browser's ViewMap when MAPVIEW.MOD
// asks (MAP_RUN with MAP_TOOL), with a v2 map's document (lib/mapdoc.h) and image (lib/mapobj.h) in PSRAM:
// - leave: the menu's CLOSE, OPEN AS or INFO with edits not saved: SAVE (MAPSAVE.MOD, which then leaves),
//   DISCARD EDITS (0: the host carries the choice out) or KEEP EDITING.
// - else Select: the panel (lib/tools.c) over the map's bottom five rows, the view snapped to whole tiles (its
//   rows are the BG map's, ModBackground mode 5): A's tools (MAP_TOOL_*: picking one closes it), the tile
//   tools' tile and palette, the stamp tools' stamp, the collision tool's collision and number (a door, text or
//   script by its record, named in the footer: MAPSAVE.MOD writes a TEXT's as its constant), and what
//   MAPEDIT.MOD does at once (MAP_RUN with MAP_EDIT): the selection deleted, drawn earlier or later, given the
//   panel's collision; undo, redo (Ctrl+Z, Ctrl+Y too). The collision overlay's toggle; a second page for
//   the top row (MapContext.page: the drawing tools, or collision, draw order and the chunk's box, MAPCHUNK.MOD). The footer
//   names the highlighted button. B or Select closes it; Start closes it and opens the menu (VIEW_MENU).
// It returns MAP_RUN with run 0, MAPVIEW.MOD again (state MAP_RESUME, kept 1: the screen as it was).
#include "../build/modules/sdk.h"
#include "lib/mapobj.h"
#include "lib/mapsym.h"
#include "lib/text.h"
#include "lib/tools.h"
#include "lib/tool_icons.h"
#include "mapview.h"
#include "view.h"

#ifdef HOST_TEST
extern unsigned char host_vbk;
#define VBK host_vbk
#else
#define VBK (*(volatile unsigned char*)0xFF4F)
#endif
#define PANEL_MAP ((unsigned char*)0x9C00) // the panel's rows (ModBackground mode 5), its tiles at $8000
#define PANEL_TILE 42 // (TMAPTOOL's: DMG past the bars' 2-41; GBC bank 1), 20 a row
#define PANEL_LINE (PANEL_TILE + 80)
#define TIL MAP_TIL

// the panel's buttons: A's tools (MAP_TOOL_*), then the rest, in their strings' order (S_MAP_TOOL_SELECT on)
#define B_TILE_PREV 9
#define B_TILE_NEXT 10
#define B_STAMP_PREV 11
#define B_STAMP_NEXT 12
#define B_PALETTE 13
#define B_DELETE 14 // MAPEDIT.MOD's, in asks' order
#define B_EARLIER 15
#define B_LATER 16
#define B_UNDO 17
#define B_REDO 18
#define B_COLL_PREV 19
#define B_COLL_NEXT 20
#define B_SET_COLL 21 // MAPEDIT.MOD's too
#define B_EXTRA_PREV 22
#define B_EXTRA_NEXT 23
#define B_OVERLAY 24
#define B_PAGE 25
#define B_CHUNK 26 // MAPCHUNK.MOD
#define G TOOL_GAP
// the pages (MapContext.page): their top rows differ, the bottom one's the same
static const unsigned char layouts[2][2 * TOOLS_ENTRIES] = {
  {MAP_TOOL_TILE, B_TILE_PREV, B_TILE_NEXT, MAP_TOOL_TILES, G, MAP_TOOL_STAMP, B_STAMP_PREV, B_STAMP_NEXT, MAP_TOOL_STAMPS, G, B_PALETTE,
   MAP_TOOL_SELECT, MAP_TOOL_PICK, MAP_TOOL_MOVE, MAP_TOOL_COPY, G, B_DELETE, B_UNDO, B_REDO, G, B_OVERLAY, B_PAGE},
  {MAP_TOOL_COLLIDE, B_COLL_PREV, B_COLL_NEXT, B_SET_COLL, G, B_EXTRA_PREV, B_EXTRA_NEXT, G, B_EARLIER, B_LATER, B_CHUNK,
   MAP_TOOL_SELECT, MAP_TOOL_PICK, MAP_TOOL_MOVE, MAP_TOOL_COPY, G, B_DELETE, B_UNDO, B_REDO, G, B_OVERLAY, B_PAGE}};
static const unsigned char icons[] = { // by button, from MAP_TOOL_SELECT (0: drawn here)
  ICON_SELECT, 0, ICON_RECT, 0, ICON_RECT, ICON_PICKER, ICON_MOVE, ICON_COPY, 0,
  ICON_SHIFT_L, ICON_SHIFT_R, ICON_SHIFT_L, ICON_SHIFT_R, 0, ICON_DELETE, ICON_SHIFT_D, ICON_SHIFT_U, ICON_UNDO, ICON_REDO,
  ICON_SHIFT_L, ICON_SHIFT_R, ICON_FILL, ICON_SHIFT_L, ICON_SHIFT_R, ICON_OVERLAY, ICON_PAGE, ICON_CHUNK};
static const char glyphs[] = COLLISION_GLYPHS;
// the records a collision's number counts (door, text, script: the panel steps through them, named); 0: a number
static const unsigned char extra_kinds[COLLISIONS] = {0, 0, 0, K_DOOR, K_TEXT, 0, 0, K_SCRIPT, 0, 0};
static const unsigned char twice[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static MapContext* m;
static MapDoc doc;
static Tools tools;
static unsigned char gbc;
static unsigned char out[TB_COLS * 16]; // a panel row's tiles
static char text[3 * BOX_STRIDE + 4]; // a label, Leave's menu

// the image's byte at a (lib/mapobj.c's ObjByte: the rest of that file isn't wanted here)
unsigned char ObjByte(unsigned int a) {
  Window(MAP_IMG + (a >> 9));
  return WINDOW[a & 511];
}

// --- Stamps ---------------------------------------------------------------------------------------------------

static unsigned int StampWord(unsigned char i, unsigned char half) {
  unsigned char* s;
  Window(MAP_DOC);
  s = WINDOW + MAP_DOC_STAMPS + (i << 2) + (half << 1);
  return s[0] | (unsigned int)s[1] << 8;
}
// stamp i has tiles (a label that isn't the one after it, its width not 0)
static unsigned char StampReal(unsigned char i) {
  unsigned int a = StampWord(i, 1);
  return i < doc.stamps && (i + 1 == doc.stamps || StampWord(i + 1, 1) != a) && ObjByte(a);
}
// the next (or previous) stamp with tiles from m->stamp
static void StampStep(unsigned char back) {
  unsigned char i = m->stamp, n = doc.stamps;
  while (n--) {
    i = back ? (i ? i - 1 : doc.stamps - 1) : (i + 1 >= doc.stamps ? 0 : i + 1);
    if (StampReal(i)) {
      m->stamp = i;
      return;
    }
  }
}

// --- The collision's number -----------------------------------------------------------------------------------

// the line of the extra-th record of the collision's kind (extra_kinds), NO_STRING if none; how many there are in
// map_sym_count (0: a plain number)
static unsigned int Record(void) {
  unsigned char kind = extra_kinds[m->coll];
  map_sym_count = 0;
  return kind ? MapNth(kind, m->extra) : NO_STRING;
}
// its name: a TEXT's, a door's or script's comment
static unsigned int RecordName(void) {
  unsigned int at = Record();
  unsigned char* p;
  if (at == NO_STRING) return NO_STRING;
  p = MapLine(at) + (extra_kinds[m->coll] == K_TEXT ? LINE_FIELDS : LINE_COMMENT);
  return p[0] | (unsigned int)p[1] << 8;
}
// the number one back or on, round its records
static void ExtraStep(unsigned char back) {
  unsigned char e = back ? m->extra - 1 : m->extra + 1, n;
  Record();
  n = map_sym_count;
  if (n && e >= n) e = back ? n - 1 : 0;
  m->extra = e;
}

// --- The panel ------------------------------------------------------------------------------------------------

// the highlighted button's name (the tile's number, the stamp's name, the palette's number after its own, the
// number's record's: a TEXT's name, a door's or script's comment)
static void Label(void) {
  unsigned char id = ToolsId(&tools), i;
  unsigned int ref = NO_STRING;
  char* end = ModString(text, S_MAP_TOOL_SELECT + id);
  if (id == MAP_TOOL_TILE || id == B_PALETTE) end = PutNumber(id == B_PALETTE ? end : PutText(end, " "), id == B_PALETTE ? m->pal : m->tile);
  else if (id == MAP_TOOL_COLLIDE || (id >= B_COLL_PREV && id <= B_SET_COLL))
    end = ModString(id == MAP_TOOL_COLLIDE ? PutText(end, " ") : end, S_MAP_COLL_NONE + m->coll);
  else if (id == B_EXTRA_PREV || id == B_EXTRA_NEXT) {
    end = PutNumber(end, m->extra);
    ref = RecordName();
  }
  else if (id == MAP_TOOL_STAMP && StampReal(m->stamp)) ref = StampWord(m->stamp, 0);
  if (ref != NO_STRING) {
    *end++ = ' ';
    for (i = 0; i < 30 && (*end = MapStrByte(ref + i)) != 0; ++i) ++end;
  }
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

#ifdef HOST_TEST
void VTile(unsigned char* to, const unsigned char* from);
void VPut(unsigned char* to, unsigned char value);
#else
static void VPut(unsigned char* to, unsigned char value) __naked { // a byte to VRAM outside mode 3
  to; value;
  __asm
	ld	b, a
	ld	h, d
	ld	l, e
	di
.vput:
	ldh	a, [$FF41]
	and	a, 2
	jr	nz, .vput
	ld	[hl], b
	ei
	ret
  __endasm;
}
static void VTile(unsigned char* to, const unsigned char* from) __naked { // 16 bytes
  to; from;
  __asm
	ld	h, b
	ld	l, c
	ld	c, 16
.vtile:
	di
.vtwait:
	ldh	a, [$FF41]
	and	a, 2
	jr	nz, .vtwait
	ld	a, [hl+]
	ld	[de], a
	ei
	inc	de
	dec	c
	jr	nz, .vtile
	ret
  __endasm;
}
#endif

static unsigned char Row(unsigned char r) { return ((r - 1) << 4) + ((r - 1) << 2); } // a button row's first tile (TB_COLS 20)

// the panel's tiles: bit 0 its first row of buttons, bit 1 its second (3: the separator too)
static void Panel(unsigned char bits) {
  unsigned char r, k, *to;
  VBK = gbc;
  for (r = 0; r < TOOLS_ROWS; ++r)
    if (!r ? bits == 3 : bits & (1 << ((r - 1) >> 1))) {
      ToolsRow(&tools, r, out);
      to = (unsigned char*)0x8000 + ((unsigned int)(r ? PANEL_TILE + Row(r) : PANEL_LINE) << 4);
      for (k = 0; k < (r ? TB_COLS : 1); ++k) VTile(to + (k << 4), out + (k << 4));
    }
  VBK = 0;
}

// the panel's cells in the $9C00 map: the rows the view's line 96 starts on, from the view's left column, in
// the tile tools' palette
static void Cells9C(void) {
  unsigned char r, k, row = (unsigned char)((m->view[4] + 96u) >> 3) & 31, col = m->view[3] >> 3, *to;
  for (r = 0; r < TOOLS_ROWS; ++r)
    for (k = 0; k < TB_COLS; ++k) {
      to = PANEL_MAP + ((unsigned int)((row + r) & 31) << 5) + ((col + k) & 31);
      VPut(to, r ? PANEL_TILE + Row(r) + k : PANEL_LINE);
      if (gbc) {
        VBK = 1;
        VPut(to, 8 | m->pal);
        VBK = 0;
      }
    }
}

static unsigned char* TileData(unsigned char t) {
  Window(TIL + (t >> 5));
  return WINDOW + ((t & 31) << 4);
}

// the panel's buttons (lib/tools.h): the tile twice its size, the stamp's top left 2x2 tiles, the palette's
// colours, else an icon
unsigned char ToolsButton(unsigned char id, unsigned char lit, unsigned char* art) {
  unsigned char y, half, lo, hi, *q, *p, w, h;
  unsigned int a;
  lit;
  for (y = 0; y < 64; ++y) art[y] = 0;
  if (id == MAP_TOOL_TILE || id == MAP_TOOL_COLLIDE) { // the tile, or the collision's letter (ui_font's), twice its size
    p = TileData(id == MAP_TOOL_TILE ? m->tile : (unsigned char)glyphs[m->coll]);
    for (y = 0; y < 16; ++y) {
      lo = p[(y >> 1) << 1];
      hi = p[((y >> 1) << 1) + 1];
      for (half = 0; half < 2; ++half) {
        q = art + ((((y >> 3) << 1) | half) << 4) + ((y & 7) << 1);
        q[0] = twice[half ? lo & 15 : lo >> 4];
        q[1] = twice[half ? hi & 15 : hi >> 4];
      }
    }
  }
  else if (id == MAP_TOOL_STAMP) {
    if (!StampReal(m->stamp)) return 1;
    a = StampWord(m->stamp, 1);
    w = ObjByte(a);
    h = ObjByte(a + 1);
    for (y = 0; y < 4; ++y)
      if ((y & 1) < w && (y >> 1) < h) {
        half = ObjByte(a + 2 + (y >> 1 ? w : 0) + (y & 1));
        p = TileData(half);
        for (lo = 0; lo < 16; ++lo) art[(y << 4) + lo] = p[lo];
      }
  }
  else if (id == B_PALETTE) for (y = 0; y < 64; ++y) art[y] = (y & 1 ? y >= 32 : (y & 16) != 0) ? 0xFF : 0; // its 4 colours
  else ToolsIcon(icons[id], art);
  return 1;
}

unsigned char ToolsActive(unsigned char id) { return id == m->tool || (id == B_OVERLAY && m->overlay); }

// a button picked: 1 if the panel goes (one of A's tools, or a request for MAPEDIT.MOD: m->request)
static const unsigned char asks[5] = {MAP_ASK_DELETE, MAP_ASK_EARLIER, MAP_ASK_LATER, MAP_ASK_UNDO, MAP_ASK_REDO};
static unsigned char Pick(unsigned char id) {
  if (id < B_TILE_PREV) {
    m->tool = id;
    if (id != MAP_TOOL_SELECT && id != MAP_TOOL_MOVE && id != MAP_TOOL_COPY) m->pick = MAP_NONE;
    m->anchor[0] = MAP_NONE;
    return 1;
  }
  if (id >= B_DELETE && id <= B_REDO) {
    m->request = asks[id - B_DELETE];
    return 1;
  }
  if (id == B_SET_COLL) {
    m->request = MAP_ASK_COLLIDE;
    return 1;
  }
  if (id == B_CHUNK) {
    m->run = MAP_CHUNK;
    return 1;
  }
  if (id == B_OVERLAY) {
    m->overlay ^= 1;
    m->kept = 0; // (MAPVIEW.MOD draws it all again)
    return 1;
  }
  if (id == B_PAGE) {
    m->page ^= 1; // (apart: SDCC drops some stores made inside expressions)
    tools.layout = layouts[m->page];
  }
  else if (id == B_COLL_PREV) m->coll = m->coll ? m->coll - 1 : 9;
  else if (id == B_COLL_NEXT) m->coll = m->coll == 9 ? 0 : m->coll + 1;
  else if (id == B_EXTRA_PREV || id == B_EXTRA_NEXT) ExtraStep(id == B_EXTRA_PREV);
  else if (id == B_TILE_PREV) --m->tile;
  else if (id == B_TILE_NEXT) ++m->tile;
  else if (id == B_PALETTE) {
    m->pal = (m->pal + 1) & 7;
    Cells9C();
  }
  else StampStep(id == B_STAMP_PREV);
  Panel(3);
  Label();
  return 0;
}

// --- Leaving with edits -------------------------------------------------------------------------------------

static unsigned char Leave(void) {
  unsigned char sel = 0, key;
  ModString(text, S_SUB_SAVE);
  ModString(text + BOX_STRIDE, S_THEME_DISCARD);
  ModText(MOD_STATUS, 1, Str(S_TILE_UNSAVED));
  while (1) {
    ModString(text + 2 * BOX_STRIDE, S_THEME_KEEP);
    ModMenu(text, 3, sel);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) sel = sel ? sel - 1 : 2;
    else if (key == KEY_DOWN) sel = sel == 2 ? 0 : sel + 1;
    else if (key == KEY_ENTER) break;
    else if (key == KEY_BACKSPACE || key == KEY_MENU) {
      sel = 2;
      break;
    }
  }
  ModHideBox();
  return sel;
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char key, i, *d, result = MAP_RUN;
  unsigned int r;
  m = context;
  m->run = 0;
  m->state = MAP_RESUME;
  m->kept = 1;
  VBK = 0;
  gbc = VBK != 0xFF; // DMG's reads $FF
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  if (m->leave) {
    ModBackground(0, 0); // (the text back for the menu's box)
    i = Leave();
    if (i == 1) return 0; // DISCARD EDITS: m->leave's (the host's to carry out)
    if (i == 0) { // SAVE: MAPSAVE.MOD, which leaves if it saved
      m->state = MAP_SAVE;
      m->run = MAP_SAVER;
      return MAP_RUN;
    }
    m->leave = 0;
    m->kept = 0;
    return MAP_RUN;
  }
  m->request = 0;
  if (!StampReal(m->stamp)) StampStep(0); // (the first that has tiles)
  m->view[3] &= ~7; // whole tiles: the panel's rows are the BG map's
  m->view[4] &= ~7;
  tools.layout = d = (unsigned char*)layouts[m->page & 1];
  for (i = 0; i < 2 * TOOLS_ENTRIES; ++i) if (d[i] == m->tool) { // the tool's button highlighted
    tools.row = i >= TOOLS_ENTRIES;
    tools.index = i - (tools.row ? TOOLS_ENTRIES : 0);
  }
  r = (unsigned int)m->view[4] << 8 | m->view[3];
  ModBackground(5, r);
  Panel(3);
  Cells9C();
  Label();
  while (1) {
    key = ModKey();
    ModBackground(5, r); // (after a text row's drawn: the bars' events again, the panel's with them)
    if (!key) continue;
    if (key == KEY_MENU) {
      result = VIEW_MENU;
      break;
    }
    if (key == KEY_INFO || key == KEY_BACKSPACE) break;
    if (key == KEY_UNDO || key == KEY_REDO) {
      m->request = key == KEY_UNDO ? MAP_ASK_UNDO : MAP_ASK_REDO;
      break;
    }
    r = ToolsKey(&tools, key);
    if (TOOLS_MOVED(r)) {
      Panel(TOOLS_MOVED(r));
      Label();
    }
    else if (TOOLS_PICKED(r) != TOOL_NONE && Pick(TOOLS_PICKED(r))) break;
    r = (unsigned int)m->view[4] << 8 | m->view[3];
  }
  ModBackground(1 + m->full, (unsigned int)m->view[4] << 8 | m->view[3]); // the panel gone at once
  if (result == VIEW_MENU) m->request = 0;
  else if (m->request) m->run = MAP_EDIT;
  return result;
}
