// TILEVIEW: the tile editor's view (with TILETOOL.MOD: modules/tiles.h). A .tiles file (16 bytes of Game Boy
// 2bpp a tile, as img2rgbds.py writes them): the selected tile drawn 8x, each pixel a whole tile, framed, with 2x
// and 1x copies beside it; below, a sheet of the tiles at their size, 16 a row, the selected one inverted. Every
// text row is raw tiles (ModTiles, lib/tiles.c). The host (src/browser/viewer.c) opens the file, draws the header
// and passes the file's size, name and folder; the footer shows the tile's number and offset (* after edits).
//
// Editing: a file up to TILE_BLOCKS is read whole into PSRAM (ModLoad) and edited there, a bigger one is only
// viewed (through ModRead). The d-pad moves a cursor over the 8x tile's pixels, on into the next tile past an
// edge (the sheet is one canvas); B held moves a tile at a time. A uses the tool: the pencil paints the pixel
// (held, it paints as the cursor moves), the fill floods the pixels of its colour around it, the picker takes
// its colour. Each change is an undo step (a pencil stroke's, one a tile). Select opens the tool panel, Ctrl+Z
// and Ctrl+Y undo and redo: TILETOOL's (VIEW_TOOLS). Start (or Escape): the host's menu (VIEW_MENU), where FILE >
// SAVE, and leaving with edits, are TILETOOL's too.
//
// SGB fullscreen: the GB's VRAM is the transport, so the view is the SNES's map under the bars
// (ModBackground, as MAPVIEW's), its cells from a fixed set of tiles: a colour each for the zoom's
// pixels, the frame's edges, the 2x and 1x tiles, and a longer sheet (SGB_SHEET_ROWS); the selected
// one and the cursor's pixel in palette 1, inverted. At 512x448 a pixel of the zoom is 2x2 cells, the sheet's
// tiles at their size there (as the text's characters are). No tool panel there yet.
#include "tiles.h"
#include "lib/psram.h"
#include "lib/text.h"

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
// ModBackground's modes in SGB fullscreen (src/sgb/display.asm's FsBackground): the SNES's map
#define SNES_CELLS 4 // a row of the view's cells from x << 8 | y, each a SNES_CELL
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours, their address
#define T_TOP 4 // the SNES's tiles: 0-3 a colour each, the frame's edges and corners
#define T_BOTTOM 5
#define T_TOP_LEFT 6
#define T_TOP_RIGHT 7
#define T_BOTTOM_LEFT 8
#define T_BOTTOM_RIGHT 9
#define T_LEFT 10
#define T_RIGHT 11
#define T_BIG 12 // the 2x tile's four, a row of two at a time
#define T_SMALL 16
#define T_SHEET 32 // the sheet's, 16 a row: two rows a PSRAM block
#define SGB_SHEET_ROWS 14 // 224 of the SNES's 256 tiles
#define NO_STROKE 0xFFFF

static const unsigned char* buttons; // held (ModDriver(0x44))
static unsigned char mask[8]; // Fill's pixels
static unsigned int page, stroke; // tiles the sheet shows; the pencil's stroke's last tile (an undo step a tile)
static unsigned char sheet_rows;
// SGB fullscreen: 512x448; a zoomed pixel's cells (2 at 512x448); the cells a row sends (the view's);
// the zoom's, the 2x tile's and the sheet's top left cells
static unsigned char sgb, hires, unit, cells, rows, zx, zy, bx, by, sx, sy;
static const unsigned short greys[8] = { // palette 0's 4 colours, palette 1 inverted (BGR555)
  0x7FFF, 0x56B5, 0x294A, 0x0000, 0x0000, 0x294A, 0x56B5, 0x7FFF};
static char text[TB_STRIDE + 1];

// --- SGB fullscreen ------------------------------------------------------------------------------

#define MODE (1 | hires << 4) // ModBackground's: the map under the bars, 512x448's

// the SNES's tile and palette for the map's cell x, y
static unsigned short SnesCell(unsigned char x, unsigned char y) {
  unsigned char c, r, z = unit << 3, bit;
  if (y >= sy && (r = y - sy) < SGB_SHEET_ROWS && x >= sx && (c = x - sx) < 16)
    return (unsigned short)(T_SHEET + (r << 4) + c) << 8 | (first + ((unsigned int)r << 4) + c == current);
  if (x + 1 >= zx && x <= zx + z && y + 1 >= zy && y <= zy + z) {
    if (y + 1 == zy) c = x + 1 == zx ? T_TOP_LEFT : x == zx + z ? T_TOP_RIGHT : T_TOP;
    else if (y == zy + z) c = x + 1 == zx ? T_BOTTOM_LEFT : x == zx + z ? T_BOTTOM_RIGHT : T_BOTTOM;
    else if (x + 1 == zx) c = T_LEFT;
    else if (x == zx + z) c = T_RIGHT;
    else { // a pixel of the selected tile: its colour's, the cursor's inverted
      r = (y - zy) >> hires;
      z = (x - zx) >> hires;
      bit = 0x80 >> z;
      c = (tile[r << 1] & bit ? 1 : 0) | (tile[(r << 1) + 1] & bit ? 2 : 0);
      return (unsigned short)c << 8 | (z == m.x && r == m.y);
    }
    return (unsigned short)c << 8;
  }
  if (y >= by && y < by + 2 && x >= bx && x < bx + 2) return (unsigned short)(T_BIG + ((y - by) << 1) + x - bx) << 8;
  if (y == by + 1 && x == bx + 3) return T_SMALL << 8;
  return 0;
}

// the map's row y, from its left
static void SnesRow(unsigned char y) {
  unsigned char x;
  ModBackground(SNES_CELLS, y);
  for (x = 0; x < cells; ++x) ModBackground(SNES_CELL, SnesCell(x, y));
}

// the sheet's tiles (after first moves, or an edit), two rows a block
static void SnesSheet(void) {
  unsigned char r, i;
  for (r = 0; r < SGB_SHEET_ROWS; ++r) {
    unsigned int t = first + ((unsigned int)r << 4);
    Fetch(t, out, 128);
    Fetch(t + 8, out + 128, 128);
    Window(SNES_BLOCK + 1 + (r >> 1)); // after the reads: they may move it
    for (i = 0; ; ++i) {
      WINDOW[((r & 1) << 8) + i] = out[i];
      if (i == 255) break;
    }
    if (r & 1) ModBackground(SNES_TILES, T_SHEET + ((r - 1) << 4));
  }
}

// tiles 0-31: the colours, the frame, the selected tile 2x and 1x
static void SnesTiles(void) {
  unsigned char i, *p;
  Clear();
  Big(0);
  Window(SNES_BLOCK);
  for (p = WINDOW; p != WINDOW + 512; ++p) *p = 0;
  for (i = 0; i < 16; ++i) { // the colours; the edges where the GB's Frame and ZoomRow put them
    WINDOW[16 + i] = i & 1 ? 0 : 0xFF;
    WINDOW[32 + i] = i & 1 ? 0xFF : 0;
    WINDOW[48 + i] = 0xFF;
    WINDOW[T_LEFT * 16 + i] = 0x01;
    WINDOW[T_RIGHT * 16 + i] = 0x80;
    WINDOW[T_BIG * 16 + i] = Cell(BIG_COL)[i];
    WINDOW[(T_BIG + 1) * 16 + i] = Cell(BIG_COL + 1)[i];
    WINDOW[T_SMALL * 16 + i] = tile[i];
  }
  Clear();
  Big(1);
  for (i = 0; i < 16; ++i) {
    WINDOW[(T_BIG + 2) * 16 + i] = Cell(BIG_COL)[i];
    WINDOW[(T_BIG + 3) * 16 + i] = Cell(BIG_COL + 1)[i];
  }
  for (i = 0; i < 2; ++i) {
    WINDOW[T_TOP * 16 + 14 + i] = 0xFF; // line 7
    WINDOW[T_BOTTOM * 16 + i] = 0xFF; // line 0
    WINDOW[T_TOP_LEFT * 16 + 14 + i] = 0x01;
    WINDOW[T_TOP_RIGHT * 16 + 14 + i] = 0x80;
    WINDOW[T_BOTTOM_LEFT * 16 + i] = 0x01;
    WINDOW[T_BOTTOM_RIGHT * 16 + i] = 0x80;
  }
  ModBackground(SNES_TILES, 0);
}

// --- the view ------------------------------------------------------------------------------------

// "Tile 26/256  $01A0", over 4096 tiles (64 KiB) "26/65535  $0001A0" (the footer's text stops where the clock
// starts), " *" after unsaved edits
static void Footer(void) {
  unsigned long offset = (unsigned long)current << 4;
  const unsigned char* at = (const unsigned char*)&offset;
  char* end = text;
  if (count <= 4096) end = ModString(end, S_TILE_N);
  end = PutNumber(end, current);
  *end++ = '/';
  end = PutNumber(end, count);
  end = PutText(end, "  $");
  if (count > 4096) end = PutHex(end, at[2]);
  end = PutHex(end, at[1]);
  end = PutHex(end, at[0]);
  if (v->dirty) end = PutText(end, " *");
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// the 8x tile (SGB: with the 2x and 1x copies' tiles)
static void Zoom(void) {
  unsigned char y;
  if (sgb) {
    SnesTiles();
    for (y = zy; y != zy + (unit << 3); ++y) SnesRow(y);
    ModBackground(MODE, 0); // sent before the footer draws
  }
  else for (y = 0; y < 8; ++y) ZoomRow(y);
}

static void Sheet(void) {
  unsigned char r;
  if (sgb) {
    SnesSheet();
    for (r = 0; r < SGB_SHEET_ROWS; ++r) SnesRow(sy + r);
  }
  else for (r = 0; r < sheet_rows; ++r) SheetRow(r);
}

// everything but the footer
static void Draw(void) {
  unsigned char r;
  if (sgb) {
    ModBackground(MODE, 0); // the map, before anything else draws
    for (r = 0; r < 16; ++r) ((unsigned short*)out)[r] = r < 8 ? greys[r] : 0;
    for (; r < 32; ++r) ((unsigned short*)out)[r] = 0;
    ModBackground(SNES_COLORS, (unsigned short)out);
    SnesSheet();
    Zoom();
    for (r = 0; r < rows; ++r) if (r < zy || r >= zy + (unit << 3)) SnesRow(r);
    ModBackground(MODE, 0);
  }
  else {
    Frame(0, 7);
    Frame(9, 0);
    Zoom();
    Sheet();
  }
}

// tile next selected: the sheet's rows as they change, the 8x tile
static void Go(unsigned int next) {
  unsigned int was = current, top = first;
  unsigned char a, b;
  current = next;
  if (next < first) first = next & ~15u;
  else if (next >= first + page) first = (next & ~15u) - (page - 16);
  Fetch(current, tile, 16);
  if (first != top) Sheet();
  else { // the selection's rows (SGB: its palette)
    a = (unsigned char)((was - first) >> 4);
    b = (unsigned char)((next - first) >> 4);
    if (sgb) { SnesRow(sy + a); if (a != b) SnesRow(sy + b); }
    else { SheetRow(a); if (a != b) SheetRow(b); }
  }
  Zoom();
  Footer();
}

// --- editing -------------------------------------------------------------------------------------

// the selected tile changed: into PSRAM, its rows drawn again (y: the pixel row changed, 8 all of them)
static void Changed(unsigned char y) {
  Store();
  if (sgb) {
    Zoom();
    SnesSheet();
  }
  else {
    if (y < 8) {
      ZoomRow(y);
      if (y != BIG_Y) ZoomRow(BIG_Y); // the 2x and 1x copies
      if (y != BIG_Y + 1) ZoomRow(BIG_Y + 1);
    }
    else Zoom();
    SheetRow((unsigned char)((current - first) >> 4));
  }
  Footer();
}

// the pixels of the cursor's colour joined to it (not diagonally) in the pencil's
static void Fill(void) {
  unsigned char x, y, bit, from = Get(tile, m.x, m.y), more = 1;
  if (from == m.color) return;
  Push();
  for (y = 0; y < 8; ++y) mask[y] = 0;
  mask[m.y] = 0x80 >> m.x;
  while (more)
    for (more = y = 0; y < 8; ++y)
      for (x = 0, bit = 0x80; x < 8; ++x, bit >>= 1)
        if (!(mask[y] & bit) && Get(tile, x, y) == from &&
            ((mask[y] & (bit << 1 | bit >> 1)) || (y && (mask[y - 1] & bit)) || (y < 7 && (mask[y + 1] & bit)))) {
          mask[y] |= bit;
          more = 1;
          Set(x, y, m.color);
        }
  Set(m.x, m.y, m.color);
  Changed(8);
}

// A's tool at the cursor
static void Use(void) {
  if (m.tool == B_PICKER) {
    m.color = Get(tile, m.x, m.y);
    m.tool = B_PENCIL;
  }
  else if (!m.editable) ModText(MOD_STATUS, 1, Str(S_FILE_TOO_BIG));
  else if (m.tool == B_FILL) Fill();
  else if (Get(tile, m.x, m.y) != m.color) {
    if (stroke != current) { // a stroke's first pixel in the tile
      Push();
      stroke = current;
    }
    Set(m.x, m.y, m.color);
    Changed(m.y);
  }
}

// the file into PSRAM if it fits: editable. The last tile's bytes past its end are zeros
static void Read(void) {
  ModuleLoad load;
  unsigned int end = (unsigned int)v->size & 511;
  if (v->size > (unsigned long)TILE_BLOCKS * 512) return;
  load.block = TILE_BLOCK;
  load.blocks = TILE_BLOCKS;
  if (ModLoad(v->name, &load)) return;
  Window(TILE_BLOCK + (unsigned int)(v->size >> 9));
  while (end & 15) WINDOW[end++] = 0;
  m.editable = 1;
}

// Start (or Escape): the host's menu (VIEW_MENU), where the view is kept in context; B stays
unsigned char ModuleMain(ViewContext* context) {
  unsigned int next, cx, cy; // the cursor on the sheet as one canvas, 16 tiles wide
  unsigned char key, step, request = 0, redraw = context->redraw;
  TilesBegin(context);
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  buttons = (const unsigned char*)ModDriver(0x44);
  hires = sgb && v->hires;
  stroke = NO_STROKE;
  v->redraw = 0;
  if (!v->records || m.magic != META_MAGIC) { // the first time
    m.magic = META_MAGIC;
    m.color = B_BLACK;
    m.tool = B_PENCIL;
    Read();
    v->records = 1;
  }
  sheet_rows = sgb ? SGB_SHEET_ROWS : SHEET_ROWS;
  page = sheet_rows << 4;
  if (current < first || current >= first + page) first = current & ~15u; // (from the GB's shorter sheet)
  if (sgb) { // the GB's layout, centred: 32x28 cells (the bars rows 0 and 27), or 64x56 (0-1, 54-55)
    unit = hires + 1;
    cells = hires ? 65 : 33;
    rows = hires ? 57 : 29;
    zx = hires ? 21 : 9;
    zy = hires ? 13 : 3;
    bx = zx + (unit << 3) + 3;
    by = zy + (hires ? 7 : 3);
    sx = hires ? 24 : zx;
    sy = zy + (unit << 3) + 1;
  }
  Fetch(current, tile, 16);
  if (redraw & TILE_SHEET) Sheet(); // over the panel TILETOOL took down
  else {
    ModHideBox(); // the host's loading box; hiding it redraws text rows, so before the tiles
    Draw();
  }
  if (!(redraw & TILE_FOOTER)) Footer();
  while (1) {
    key = ModKey();
    if (!key) continue;
    if (key == KEY_MENU) break;
    if (key == KEY_UNDO || key == KEY_REDO) {
      request = key == KEY_UNDO ? VIEW_UNDO : VIEW_REDO;
      break;
    }
    if (key == KEY_INFO) { // Select (Tab): the tool panel
      if (sgb) continue;
      request = VIEW_PANEL;
      break;
    }
    if (key == KEY_ENTER) {
      stroke = NO_STROKE; // (A's press starts a stroke)
      Use();
      continue;
    }
    // the arrows: a pixel, on into the next tile past an edge, or with B held a tile; Page Up/Down, Home/End
    step = *buttons & PADF_B ? 8 : 1;
    cx = (current & 15) << 3 | m.x;
    cy = (current >> 4) << 3 | m.y;
    if (key == KEY_LEFT) { if (cx >= step) cx -= step; }
    else if (key == KEY_RIGHT) { if (cx + step < 128) cx += step; }
    else if (key == KEY_UP) { if (cy >= step) cy -= step; }
    else if (key == KEY_DOWN) cy += step;
    else if (key == KEY_PAGE_UP) cy = cy >= page >> 1 ? cy - (page >> 1) : cy & 7;
    else if (key == KEY_PAGE_DOWN) cy += page >> 1;
    else if (key == KEY_HOME) cx = cy = 0;
    else if (key == KEY_END) cy = 0xFFF0;
    else continue;
    next = (cy >> 3) << 4 | cx >> 3;
    if (next >= count) { // past the last tile: an arrow stays, End and Page Down go to it
      if (key < KEY_HOME) continue;
      next = count - 1;
    }
    key = m.y;
    m.x = cx & 7;
    m.y = cy & 7;
    if (next != current) Go(next);
    else if (sgb) Zoom();
    else {
      ZoomRow(key);
      if (key != m.y) ZoomRow(m.y);
    }
    if (m.tool == B_PENCIL && (*buttons & PADF_A)) Use(); // a stroke
  }
  TilesKeep();
  v->request = request;
  return request ? VIEW_TOOLS : VIEW_MENU;
}
