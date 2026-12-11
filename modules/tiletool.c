// TILETOOL: the tile editor's other half (modules/tiles.h), run by the host when TILEVIEW asks (VIEW_TOOLS) or
// the menu's choice needs it (ViewContext's request and leave), in this order:
// - leave: the menu's CLOSE, OPEN AS or INFO with unsaved edits: SAVE, DISCARD EDITS or KEEP EDITING; it
//   returns 0 to go (the host carries the choice out), else TILEVIEW again.
// - VIEW_SAVE: FILE > SAVE: the file written from PSRAM (ModStream), SAVED or what went wrong in the footer.
// - VIEW_UNDO, VIEW_REDO: Ctrl+Z, Ctrl+Y.
// - VIEW_PANEL: Select: the tool panel (lib/tools.c) in the bottom five text rows, where the OSK goes, over the
//   sheet but its selected row: the colours and A's tools (picking one closes the panel), undo and redo, then
//   the whole tile's flips, rotation, shifts, copy and paste, which the 8x tile and its sheet row show at once.
//   The footer names the highlighted button. B or Select closes it; Start closes it and opens the menu.
// Each edit is an undo step (Push): undo and redo swap the step's bytes with its tile's, which is selected.
#include "tiles.h"
#include "lib/psram.h"
#include "lib/stream.h"
#include "lib/text.h"
#include "lib/tools.h"

#define G TOOL_GAP
static const unsigned char layout[2 * TOOLS_ENTRIES] = {
  0, 1, 2, B_BLACK, G, B_PENCIL, B_FILL, B_PICKER, G, B_UNDO, B_REDO,
  B_FLIP_H, B_FLIP_V, B_ROTATE, G, B_SHIFT_L, B_SHIFT_R, B_SHIFT_U, B_SHIFT_D, G, B_COPY, B_PASTE};

static Tools tools;
static unsigned char old[16]; // Transform's copy of the tile
static unsigned char open; // the panel is up: what changes is drawn

static void Say(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

static void Label(void) { Say(S_TOOL_WHITE + ToolsId(&tools)); } // the highlighted button's name

static void Panel(unsigned char bits) { // the panel's rows: bit 0 its first row of buttons, bit 1 its second
  unsigned char r;
  for (r = 0; r < TOOLS_ROWS; ++r)
    if (!r ? bits == 3 : bits & (1 << ((r - 1) >> 1))) {
      ToolsRow(&tools, r, out);
      ModTiles(SHEET_ROW + 1 + r, out);
    }
}

// the selected tile and its sheet row (the only one over the panel), when the panel's up
static void Show(void) {
  unsigned char y;
  if (!open) return;
  first = current & ~15u;
  for (y = 0; y < 8; ++y) ZoomRow(y);
  SheetRow(0);
}

// undo (redo 0) or redo: the step's tile selected, its bytes and the step's swapped
static void Undo(unsigned char redo) {
  unsigned char i, b, *e;
  if (redo ? !m.redos : !m.undos) return;
  if (!redo) m.head = (m.head - 1) & (UNDOS - 1);
  e = UndoStep(m.head);
  current = e[0] | (unsigned int)e[1] << 8;
  Fetch(current, tile, 16);
  e = UndoStep(m.head); // (Fetch moved the window)
  for (i = 0; i < 16; ++i) {
    b = e[16 + i];
    e[16 + i] = tile[i];
    tile[i] = b;
  }
  if (redo) {
    m.head = (m.head + 1) & (UNDOS - 1);
    --m.redos;
    ++m.undos;
  }
  else {
    --m.undos;
    ++m.redos;
  }
  Store();
  Show();
}

// a flip, rotation or shift of the selected tile: each pixel from where it was
static void Transform(unsigned char id) {
  unsigned char x, y, fx, fy;
  for (x = 0; x < 16; ++x) old[x] = tile[x];
  for (y = 0; y < 8; ++y)
    for (x = 0; x < 8; ++x) {
      fx = x;
      fy = y;
      if (id == B_FLIP_H) fx = 7 - x;
      else if (id == B_FLIP_V) fy = 7 - y;
      else if (id == B_ROTATE) { fx = y; fy = 7 - x; } // clockwise
      else if (id == B_SHIFT_L) ++fx;
      else if (id == B_SHIFT_R) --fx;
      else if (id == B_SHIFT_U) ++fy;
      else --fy;
      Set(x, y, Get(old, fx & 7, fy & 7));
    }
}

// a panel's button picked: 1 if the panel goes (a colour or one of A's tools)
static unsigned char Pick(unsigned char id) {
  unsigned char i;
  if (id <= B_PICKER) {
    if (id <= B_BLACK) m.color = id;
    else m.tool = id;
    return 1;
  }
  if (id == B_UNDO || id == B_REDO) Undo(id == B_REDO);
  else if (id == B_COPY) {
    for (i = 0; i < 16; ++i) m.clip[i] = tile[i];
    m.clipped = 1;
  }
  else if (!m.editable) Say(S_FILE_TOO_BIG);
  else if (id == B_PASTE && !m.clipped) Say(S_CLIPBOARD_EMPTY);
  else {
    Push();
    if (id == B_PASTE) for (i = 0; i < 16; ++i) tile[i] = m.clip[i];
    else Transform(id);
    Store();
    Show();
  }
  return 0;
}

// the panel's buttons (lib/tools.h): a colour's a square of it, framed, on dark grey while highlighted
unsigned char ToolsButton(unsigned char id, unsigned char lit, unsigned char* art) {
  unsigned char y, *q;
  unsigned int inner, edge, lo, hi;
  if (id > B_BLACK) {
    ToolsIcon(id - B_PENCIL, art);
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

unsigned char ToolsActive(unsigned char id) { return id == m.color || id == m.tool; }

// the file written from PSRAM (ModStream, its handle and data in the host's scratch: WRAM), in 256-byte
// pieces; SAVED or what went wrong in the footer. 0 if it was
static unsigned char Save(void) {
  ModuleStream* s;
  unsigned int pieces = (unsigned int)((v->size + 255) >> 8), piece, n, i;
  unsigned char result = 0, closed, last = (unsigned char)v->size, *data;
  char* d;
  ModStream(STREAM_SCRATCH, &s);
  data = (unsigned char*)(s + 1);
  s->data = (char*)data;
  d = PutText((char*)data, v->dir);
  *d++ = '/';
  PutText(d, v->name)[0] = 0;
  if (!(result = ModStream(STREAM_REPLACE_OPEN, s))) {
    for (piece = 0; piece < pieces; ++piece) {
      n = piece + 1 == pieces && last ? last : 256;
      Window(TILE_BLOCK + (piece >> 1));
      for (i = 0; i < n; ++i) data[i] = WINDOW[((piece & 1) << 8) + i];
      s->count = n;
      if ((result = ModStream(STREAM_WRITE, s))) break;
      if (s->done != n) {
        result = 0xFF; // the card's full
        break;
      }
    }
    closed = ModStream(STREAM_CLOSE, s);
    if (!result) result = closed;
  }
  if (!result) v->dirty = 0;
  Say(!result ? S_SAVED : result == 0xFF ? S_DISK_FULL : S_SD_ERROR);
  return result;
}

// leaving with unsaved edits: SAVE, DISCARD EDITS or KEEP EDITING; 1 to go
static unsigned char Leave(void) {
  unsigned char sel = 0, key;
  ModString((char*)out, S_SUB_SAVE);
  ModString((char*)out + BOX_STRIDE, S_THEME_DISCARD);
  ModString((char*)out + 2 * BOX_STRIDE, S_THEME_KEEP);
  Say(S_TILE_UNSAVED);
  while (1) {
    ModMenu((const char*)out, 3, sel);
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
  if (sel) return sel == 1;
  v->redraw = TILE_FOOTER; // (what went wrong, if it did)
  return !Save();
}

unsigned char ModuleMain(ViewContext* context) {
  unsigned char request = context->request, key, result = VIEW_TOOLS;
  unsigned int r;
  TilesBegin(context);
  v->request = 0;
  v->redraw = 0;
  tools.layout = layout;
  tools.row = m.row;
  tools.index = m.index;
  Fetch(current, tile, 16);
  if (v->leave) {
    if (Leave()) return 0; // (v->leave: the host's to carry out)
    v->leave = 0;
  }
  else if (request == VIEW_SAVE) {
    Save();
    v->redraw = TILE_FOOTER;
  }
  else if (request == VIEW_UNDO || request == VIEW_REDO) Undo(request == VIEW_REDO);
  else if (request == VIEW_PANEL) {
    open = 1;
    Show(); // the selected tile's row the sheet's only one
    Panel(3);
    Label();
    while (1) {
      key = ModKey();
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
    if (result == VIEW_TOOLS) v->redraw = TILE_SHEET; // (the menu: everything again after it)
    m.row = tools.row;
    m.index = tools.index;
  }
  TilesKeep();
  return result;
}
