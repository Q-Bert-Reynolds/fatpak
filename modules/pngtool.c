// PNGTOOL: the PNG editor's tools (lib/pngdoc.h), run when a view asks (PngState.request) or the menu's choice
// needs it, in this order:
// - leave: the menu's CLOSE, OPEN AS or INFO with unsaved edits: SAVE (PNGSAVE.MOD, which then leaves), DISCARD
//   EDITS (0: the host carries the choice out) or KEEP EDITING.
// - PNG_ASK_PANEL: Select: the tool panel (lib/tools.c) in the view's bottom five rows: the colours, A's tools
//   (picking one closes it), undo and redo; then the cursor's cell flipped, rotated or shifted, the other view
//   (pixels or cells), and the cell's next palette (an indexed image: each index + 4, past the palette back to
//   the first; a GIF: its next frame). Over the cell view (the BG map's $9C00 rows, ModBackground mode 5, as TMAPTOOL's) a change shows
//   at once; over the pixel view (raw tile rows, as TILETOOL's) a change closes it, the view showing it. The
//   footer names the highlighted button. B or Select closes it; Start closes it and opens the menu.
// Then the view again (MAP_RUN), which draws everything.
#include "lib/pngshow.h"
#include "lib/tools.h"
#include "lib/tool_icons.h"

#define SHEET_ROW 10 // PNGEDIT.MOD's: the panel goes over its rows from here
#define B_BLACK 3 // the panel's buttons: 0-3 the colours, then A's tools (PNG_PENCIL...), in their strings' order
#define B_UNDO 7 // (S_TOOL_WHITE on, to S_TOOL_SHIFT_D)
#define B_REDO 8
#define B_FLIP_H 9
#define B_FLIP_V 10
#define B_ROTATE 11
#define B_SHIFT_L 12
#define B_SHIFT_R 13
#define B_SHIFT_U 14
#define B_SHIFT_D 15
#define B_ZOOM 16 // S_PNG_ZOOM, S_PNG_NEXT_PALETTE
#define B_PALETTE 17

#define G TOOL_GAP
static const unsigned char layout[2 * TOOLS_ENTRIES] = {
  0, 1, 2, B_BLACK, G, PNG_PENCIL, PNG_FILL, PNG_PICKER, G, B_UNDO, B_REDO,
  B_FLIP_H, B_FLIP_V, B_ROTATE, G, B_SHIFT_L, B_SHIFT_R, B_SHIFT_U, B_SHIFT_D, G, B_ZOOM, B_PALETTE};

static Tools tools;
static unsigned char out[TB_COLS * 16]; // a panel row's tiles
static unsigned char cells; // the panel's over the cell view
static char lines[3 * BOX_STRIDE];

static char said[LANG_MAX + 1];
static void Say(unsigned int id) {
  ModString(said, id);
  ModText(MOD_STATUS, 1, said);
}

static void Label(void) { // the highlighted button's name
  unsigned char id = ToolsId(&tools);
  Say(id == B_PALETTE && png.type == PNG_GIF ? S_PNG_NEXT_FRAME : id >= B_ZOOM ? S_PNG_ZOOM + id - B_ZOOM : cells && id >= PNG_PENCIL && id <= PNG_PICKER ? S_PNG_STAMP + id - PNG_PENCIL : S_TOOL_WHITE + id);
}

// the panel's rows: bit 0 its first row of buttons, bit 1 its second (3: the separator too)
static void Panel(unsigned char bits) {
  unsigned char r, k, *to;
  if (cells) VBK = gbc;
  for (r = 0; r < TOOLS_ROWS; ++r)
    if (!r ? bits == 3 : bits & (1 << ((r - 1) >> 1))) {
      ToolsRow(&tools, r, out);
      if (!cells) {
        ModTiles(SHEET_ROW + 1 + r, out);
        continue;
      }
      to = (unsigned char*)0x8000 + ((r ? PANEL_TILE + PngTimes(r - 1, TB_COLS) : PANEL_LINE) << 4);
      for (k = 0; k < (r ? TB_COLS : 1); ++k) VTile(to + (k << 4), out + (k << 4));
    }
  VBK = 0;
}

// the panel's cells in the $9C00 map: the rows the view's line 96 starts on, from the view's left column
static void Cells9C(void) {
  unsigned char r, k, row = ((unsigned int)(s.cam_y + 88) >> 3) & 31, col = ((unsigned int)s.cam_x >> 3) & 31,
    attr = 8 | (ShowCell(s.x, s.y) & 7), *to; // GBC: bank 1, the cursor's cell's palette
  for (r = 0; r < TOOLS_ROWS; ++r)
    for (k = 0; k < TB_COLS; ++k) {
      to = PANEL_MAP + ((unsigned int)((row + r) & 31) << 5) + ((col + k) & 31);
      VPut(to, r ? PANEL_TILE + PngTimes(r - 1, TB_COLS) + k : PANEL_LINE);
      if (gbc) {
        VBK = 1;
        VPut(to, attr);
        VBK = 0;
      }
    }
}

// a panel's button picked: an edit for PNGDO.MOD (s.request), or a colour, tool or view
static void Pick(unsigned char id) {
  if (id <= B_BLACK) s.color = id;
  else if (id <= PNG_PICKER) s.tool = id;
  else if (id == B_ZOOM) s.view = s.view == PNG_CELL_TOOLS ? PNG_PIXEL_TOOLS : PNG_CELL_TOOLS;
  else s.request = id == B_UNDO ? PNG_ASK_UNDO : id == B_REDO ? PNG_ASK_REDO : id; // (PNG_DO_*: the buttons' numbers)
}

// the panel's buttons (lib/tools.h): a colour's a square of it, framed, on dark grey while highlighted
unsigned char ToolsButton(unsigned char id, unsigned char lit, unsigned char* art) {
  unsigned char y, *q;
  unsigned int inner, edge, lo, hi;
  if (id > B_BLACK) {
    ToolsIcon(id == B_ZOOM ? ICON_ZOOM : id != B_PALETTE ? id - PNG_PENCIL : png.type == PNG_GIF ? ICON_PAGE : ICON_PALETTE, art);
    return 1;
  }
  for (y = 0; y < 16; ++y) {
    inner = y >= 4 && y < 12 ? 0x0FF0 : 0;
    edge = y == 3 || y == 12 ? 0x1FF8 : inner ? 0x1008 : 0;
    lo = (id & 1 ? inner : 0) | edge;
    hi = (id & 2 ? inner : 0) | edge | (lit ? ~(inner | edge) : 0);
    q = art + ((y >> 3) << 5) + ((y & 7) << 1);
    q[0] = lo >> 8;
    q[1] = hi >> 8;
    q[16] = (unsigned char)lo;
    q[17] = (unsigned char)hi;
  }
  return 0;
}

unsigned char ToolsActive(unsigned char id) { return id == s.color || id == s.tool; }

// leaving with unsaved edits: SAVE, DISCARD EDITS or KEEP EDITING (lib/edit.c's question)
static unsigned char Leave(void) {
  unsigned char sel = 0, key;
  ModBackground(0, 0); // (the text back for the box)
  ModString(lines, S_SUB_SAVE);
  ModString(lines + BOX_STRIDE, S_THEME_DISCARD);
  ModString(lines + 2 * BOX_STRIDE, S_THEME_KEEP);
  Say(S_TILE_UNSAVED);
  while (1) {
    ModMenu(lines, 3, sel);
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
  unsigned char request, key, result = 0;
  unsigned int r;
  PngBegin(context);
  request = s.request;
  s.request = 0;
  ShowBegin();
  if (m->leave) {
    key = Leave();
    if (key == 1) return 0; // DISCARD EDITS: m->leave's (the host's to carry out)
    if (key == 0) { // SAVE: PNGSAVE.MOD, which leaves if it saved
      PngKeep();
      m->state = MAP_SAVE;
      m->run = MAP_PNG_SAVE;
      return MAP_RUN;
    }
    m->leave = 0;
  }
  else if (request == PNG_ASK_PANEL && !sgb) {
    cells = s.view == PNG_CELL_TOOLS;
    tools.layout = layout;
    tools.row = s.row;
    tools.index = s.index;
    if (cells) {
      s.cam_x = (s.cam_x + 4) & ~7; // whole cells: the panel's rows are the BG map's
      s.cam_y = (s.cam_y + 4) & ~7;
      Show(); // (a module run between takes the $8800 tiles)
      ShowScroll(5);
      Panel(3);
      Cells9C();
    }
    else Panel(3);
    Label();
    while (1) {
      key = ModKey();
      if (cells) ShowScroll(5); // (after a text row's drawn: the bars' events again, the panel's with them)
      if (!key) continue;
      if (key == KEY_MENU) {
        result = VIEW_MENU;
        break;
      }
      if (key == KEY_INFO || key == KEY_BACKSPACE) break;
      if (key == KEY_UNDO || key == KEY_REDO) {
        s.request = key == KEY_UNDO ? PNG_ASK_UNDO : PNG_ASK_REDO;
        break;
      }
      r = ToolsKey(&tools, key);
      if (TOOLS_MOVED(r)) {
        Panel(TOOLS_MOVED(r));
        Label();
      }
      else if (TOOLS_PICKED(r) != TOOL_NONE) {
        Pick(TOOLS_PICKED(r));
        break;
      }
    }
    if (cells) ShowScroll(1); // the panel gone at once
    s.row = tools.row;
    s.index = tools.index;
    if (s.request) { // an edit: PNGDO.MOD, then the panel again over the cell view
      s.panel = cells;
      PngKeep();
      m->run = MAP_PNG_DO;
      return MAP_RUN;
    }
  }
  PngKeep();
  if (result) {
    PngView(); // (after the menu)
    return result;
  }
  return PngView();
}
