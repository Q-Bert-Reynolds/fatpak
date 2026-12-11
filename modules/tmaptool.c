// TMAPTOOL: the tilemap editor's other half (lib/tmap.h), run by the host when TMAPVIEW asks (VIEW_TOOLS) or
// the menu's choice needs it (ViewContext's request and leave), in this order:
// - leave: the menu's CLOSE, OPEN AS or INFO with unsaved edits: SAVE, DISCARD EDITS or KEEP EDITING (the text
//   back for its box first); it returns 0 to go (the host carries the choice out), else TMAPVIEW again.
// - VIEW_SAVE: FILE > SAVE: the .tilemap written from PSRAM (lib/edit.c), SAVED or what went wrong in the footer.
// - TMAP_UNDO, TMAP_REDO: Ctrl+Z, Ctrl+Y.
// - TMAP_PANEL: Select: the tool panel (lib/tools.c) over the map's bottom five rows, the view snapped to whole
//   cells: a page of ten tiles, drawn twice their size (GBC: in the cursor's cell's palette), and the page before
//   and after; the pencil, fill and picker; undo and redo; replacing every cell of the cursor's tile with the
//   pencil's. Picking a tile or one of A's tools closes it. The footer names the highlighted button. B or Select
//   closes it; Start closes it and opens the menu.
// The panel is the BG map's: ModBackground mode 5 shows the $9C00 map's rows from line 96 with the $8000 tiles,
// where the panel's rows go (tiles PANEL_TILE on, GBC bank 1), in the rows under the view's at the snapped scroll.
// Each edit is an undo step (Push): undo and redo swap the map with its copy.
#include "lib/tmap.h"
#include "lib/edit.h"
#include "lib/text.h"
#include "lib/tools.h"
#include "lib/tool_icons.h"

#define G TOOL_GAP
static const unsigned char layout[2 * TOOLS_ENTRIES] = {
  0, 1, 2, 3, 4, G, B_PENCIL, B_FILL, B_PICKER, G, B_UNDO,
  5, 6, 7, 8, 9, G, B_PREV, B_NEXT, B_REPLACE, G, B_REDO};
static const unsigned char icons[] = {ICON_PENCIL, ICON_FILL, ICON_PICKER, ICON_UNDO, ICON_REDO, ICON_SHIFT_L, ICON_SHIFT_R, ICON_REPLACE_ALL};
static const unsigned char twice[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static Tools tools;
static unsigned char out[TB_COLS * 16]; // a panel row's tiles
static char text[24];

static void Say(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

// the tiles there are to pick: the file's (a _2x image's quarters), up to 256
static unsigned int Count(void) {
  unsigned int n = s.doubled ? s.tiles << 2 : s.tiles;
  return n > 256 ? 256 : n;
}

// the highlighted button's name
static void Label(void) {
  unsigned char id = ToolsId(&tools);
  if (id < PAGE) {
    *PutNumber(PutText(text, Str(S_TILE_N)), Times(s.page, PAGE) + id) = 0;
    ModText(MOD_STATUS, 1, text);
  }
  else Say(id < B_PREV ? S_TOOL_PENCIL + id - B_PENCIL : S_TOOL_PREV + id - B_PREV);
}

// the panel's tiles: bit 0 its first row of buttons, bit 1 its second (3: the separator too)
static void Panel(unsigned char bits) {
  unsigned char r, k, *to;
  VBK = gbc;
  for (r = 0; r < TOOLS_ROWS; ++r)
    if (!r ? bits == 3 : bits & (1 << ((r - 1) >> 1))) {
      ToolsRow(&tools, r, out);
      to = (unsigned char*)0x8000 + ((r ? PANEL_TILE + Times(r - 1, TB_COLS) : PANEL_LINE) << 4);
      for (k = 0; k < (r ? TB_COLS : 1); ++k) VTile(to + (k << 4), out + (k << 4));
    }
  VBK = 0;
}

// the panel's cells in the $9C00 map: the rows the view's line 96 starts on, from the view's left column
static void Cells9C(void) {
  unsigned char r, k, row = ((unsigned int)(s.cam_y + 88) >> 3) & 31, col = ((unsigned int)s.cam_x >> 3) & 31,
    attr = 8 | (Cell(s.x, s.y) & 7), *to; // GBC: bank 1, the cursor's cell's palette
  for (r = 0; r < TOOLS_ROWS; ++r)
    for (k = 0; k < TB_COLS; ++k) {
      to = PANEL_MAP + ((unsigned int)((row + r) & 31) << 5) + ((col + k) & 31);
      VPut(to, r ? PANEL_TILE + Times(r - 1, TB_COLS) + k : PANEL_LINE);
      if (gbc) {
        VBK = 1;
        VPut(to, attr);
        VBK = 0;
      }
    }
}

// undo (redo 0) or redo: the map and its copy swapped, on screen
static void Undo(unsigned char redo) {
  if (redo ? !s.redos : !s.undos) return;
  if (!redo) s.head = (s.head - 1) & (UNDOS - 1);
  Snapshot(1);
  if (redo) {
    s.head = (s.head + 1) & (UNDOS - 1);
    --s.redos;
    ++s.undos;
  }
  else {
    --s.undos;
    ++s.redos;
  }
  v->dirty = 1;
  Cells();
}

// every cell of the cursor's tile given the pencil's
static void Replace(void) {
  unsigned int i, n = Times(s.rows, s.cols);
  unsigned char old = Cell(s.x, s.y) >> 8, *p;
  if (old == s.tile) return;
  Push();
  for (i = 0; i < n; ++i) {
    p = At(MAP, i);
    if (*p == old) *p = s.tile;
  }
  Cells();
}

// a panel's button picked: 1 if the panel goes (a tile or one of A's tools)
static unsigned char Pick(unsigned char id) {
  unsigned int t = Times(s.page, PAGE) + id;
  if (id < PAGE) {
    if (t >= Count()) return 0;
    s.tile = (unsigned char)t;
    if (s.tool == B_PICKER) s.tool = B_PENCIL;
    return 1;
  }
  if (id <= B_PICKER) {
    s.tool = id;
    return 1;
  }
  if (id == B_UNDO || id == B_REDO) Undo(id == B_REDO);
  else if (id == B_REPLACE) Replace();
  else {
    if (id == B_NEXT) s.page = Times(s.page + 1, PAGE) < Count() ? s.page + 1 : 0;
    else if (s.page) --s.page;
    else while (Times(s.page + 1, PAGE) < Count()) ++s.page; // (the last)
    Panel(3);
    Label();
  }
  return 0;
}

// the panel's buttons (lib/tools.h): a tile twice its size, or an icon
unsigned char ToolsButton(unsigned char id, unsigned char lit, unsigned char* art) {
  unsigned char y, half, lo, hi, *q;
  const unsigned char* p;
  unsigned int t = Times(s.page, PAGE) + id;
  lit;
  if (id >= PAGE) {
    ToolsIcon(icons[id - B_PENCIL], art);
    return 1;
  }
  for (y = 0; y < 64; ++y) art[y] = 0;
  if (t >= Count()) return 1; // (past the file's tiles: blank)
  p = At(OUT, t << 4);
  for (y = 0; y < 16; ++y) {
    lo = p[(y >> 1) << 1];
    hi = p[((y >> 1) << 1) + 1];
    for (half = 0; half < 2; ++half) {
      q = art + ((((y >> 3) << 1) | half) << 4) + ((y & 7) << 1);
      q[0] = twice[half ? lo & 15 : lo >> 4];
      q[1] = twice[half ? hi & 15 : hi >> 4];
    }
  }
  return 1;
}

unsigned char ToolsActive(unsigned char id) { return id < PAGE ? Times(s.page, PAGE) + id == s.tile : id == s.tool; }

unsigned char ModuleMain(ViewContext* context) {
  unsigned char request = context->request, key, sel, result = VIEW_TOOLS;
  unsigned int r;
  TmapBegin(context);
  v->request = 0;
  v->redraw = TMAP_KEPT;
  tools.layout = layout;
  tools.row = s.row;
  tools.index = s.index;
  if (v->leave) {
    ModBackground(0, 0); // (the text back for the menu's box)
    sel = EditLeave();
    if (sel == EDIT_DISCARD || (sel == EDIT_SAVE && !EditSave(v, MAP))) return 0; // (v->leave: the host's to carry out)
    v->leave = 0;
    v->redraw = sel == EDIT_SAVE ? TMAP_FOOTER : 0; // (what went wrong)
  }
  else if (request == VIEW_SAVE) {
    if (v->size > 1024) Say(S_FILE_TOO_BIG); // (more than the map's 2 blocks: not all of it was read)
    else EditSave(v, MAP);
    v->redraw = TMAP_KEPT | TMAP_FOOTER;
  }
  else if (request == TMAP_UNDO || request == TMAP_REDO) Undo(request == TMAP_REDO);
  else if (request == TMAP_PANEL) {
    s.cam_x = (s.cam_x + 4) & ~7; // whole cells: the panel's rows are the map's
    s.cam_y = (s.cam_y + 4) & ~7;
    Background(5);
    Panel(3);
    Cells9C();
    Label();
    while (1) {
      key = ModKey();
      Background(5); // (after a text row's drawn: the bars' events again, the panel's with them)
      if (!key) continue;
      if (key == KEY_MENU) {
        result = VIEW_MENU;
        break;
      }
      if (key == KEY_INFO || key == KEY_BACKSPACE) break;
      if (key == KEY_UNDO || key == KEY_REDO) {
        Undo(key == KEY_REDO);
        continue;
      }
      r = ToolsKey(&tools, key);
      if (TOOLS_MOVED(r)) {
        Panel(TOOLS_MOVED(r));
        Label();
      }
      else if (TOOLS_PICKED(r) != TOOL_NONE && Pick(TOOLS_PICKED(r))) break;
    }
    Background(1); // the panel gone at once
    if (result == VIEW_MENU) v->redraw = 0; // (everything again after the menu)
    s.row = tools.row;
    s.index = tools.index;
  }
  TmapKeep();
  return result;
}
