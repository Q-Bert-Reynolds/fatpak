// TILEVIEW: a .tiles file (16 bytes of Game Boy 2bpp a tile, as img2rgbds.py writes them), read
// only. The selected tile is drawn 8x, each pixel a whole tile, framed, with 2x and 1x copies beside
// it; below, a sheet of the tiles at their size, 16 a row, the selected one inverted. Every text row
// is raw tiles (ModTiles). The host (src/browser/viewer.c) opens the file, draws the header and
// passes the file's size; the footer shows the tile's number and offset.
// SGB fullscreen: the GB's VRAM is the transport, so the view is the SNES's map under the bars
// (ModBackground, as MAPVIEW's), its cells from a fixed set of tiles: a colour each for the zoom's
// pixels, the frame's edges, the 2x and 1x tiles, and a longer sheet (SGB_SHEET_ROWS); the selected
// one in palette 1, inverted. At 512x448 a pixel of the zoom is 2x2 cells, the sheet's tiles at their
// size there (as the text's characters are).
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "view.h"

#define ZOOM 2 // first column of the 8x tile, text rows 1-8 (rows 0 and 9 frame it)
#define BIG_COL 13 // 2x tile, beside zoom rows BIG_Y and BIG_Y + 1
#define BIG_Y 3
#define SMALL_COL 16 // 1x tile, beside the 2x tile's lower half
#define SHEET_COL 2
#define SHEET_ROW 10
#define SHEET_ROWS (TB_ROWS - 2 - SHEET_ROW)

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
// ModBackground's modes in SGB fullscreen (src/sgb/display.asm's FsBackground): the SNES's map
#define SNES_CELLS 4 // a row of the view's cells from x << 8 | y, each a SNES_CELL
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours, their address
#define SNES_BLOCK 0x0240 // PSRAM: the SNES's tiles, 32 a block (MAPVIEW's blocks: one viewer runs at a time)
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

static unsigned char out[TB_COLS * 16]; // a row of tiles for ModTiles
static unsigned char tile[16]; // the selected tile
static unsigned int count, current, first; // tiles, the selected one, the sheet's first (a multiple of 16)
static unsigned int page; // tiles the sheet shows
static unsigned char sheet_rows;
// SGB fullscreen: 512x448; a zoomed pixel's cells (2 at 512x448); the cells a row sends (the view's);
// the zoom's, the 2x tile's and the sheet's top left cells
static unsigned char sgb, hires, unit, cells, rows, zx, zy, bx, by, sx, sy;
static const unsigned short greys[8] = { // palette 0's 4 colours, palette 1 inverted (BGR555)
  0x7FFF, 0x56B5, 0x294A, 0x0000, 0x0000, 0x294A, 0x56B5, 0x7FFF};
static char text[TB_STRIDE + 1];
static const unsigned char doubled[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static void Clear(void) {
  unsigned int i;
  for (i = 0; i < sizeof(out); ++i) out[i] = 0;
}

// n (at most 128) bytes from tile t into dest, zeros past the end of the file
static void Fetch(unsigned int t, unsigned char* dest, unsigned char n) {
  unsigned char got = t < count ? ModRead((unsigned long)t << 4, (char*)dest, n) : 0;
  while (got < n) dest[got++] = 0;
}

static unsigned char* Cell(unsigned char col) { return out + ((unsigned int)col << 4); }

// ORs bits into lines first to first + lines - 1 of both planes of the cell at col (color 3)
static void Edge(unsigned char col, unsigned char bits, unsigned char first_line, unsigned char lines) {
  unsigned char* p = Cell(col) + (first_line << 1);
  while (lines--) { *p++ |= bits; *p++ |= bits; }
}

// row of the frame around the 8x tile: line 7 above it, line 0 below
static void Frame(unsigned char row, unsigned char line) {
  unsigned char col;
  Clear();
  for (col = ZOOM; col < ZOOM + 8; ++col) Edge(col, 0xFF, line, 1);
  Edge(ZOOM - 1, 0x01, line, 1);
  Edge(ZOOM + 8, 0x80, line, 1);
  ModTiles(row, out);
}

// half (0 top, 1 bottom) of the 2x tile
static void Big(unsigned char half) {
  unsigned char col, line, y, lo, hi, *p;
  for (col = 0; col < 2; ++col) {
    p = Cell(BIG_COL + col);
    for (line = 0; line < 8; ++line) {
      y = ((half << 2) + (line >> 1)) << 1;
      lo = tile[y];
      hi = tile[y + 1];
      if (!col) { lo >>= 4; hi >>= 4; }
      *p++ = doubled[lo & 15];
      *p++ = doubled[hi & 15];
    }
  }
}

// line y of the selected tile, 8x, with the frame's sides and the copies beside it
static void ZoomRow(unsigned char y) {
  unsigned char x, bit = 0x80, lo, hi, line, *p;
  Clear();
  for (x = 0; x < 8; ++x, bit >>= 1) {
    lo = tile[y << 1] & bit ? 0xFF : 0;
    hi = tile[(y << 1) + 1] & bit ? 0xFF : 0;
    p = Cell(ZOOM + x);
    for (line = 0; line < 8; ++line) { *p++ = lo; *p++ = hi; }
  }
  Edge(ZOOM - 1, 0x01, 0, 8);
  Edge(ZOOM + 8, 0x80, 0, 8);
  if (y == BIG_Y || y == BIG_Y + 1) Big(y - BIG_Y);
  if (y == BIG_Y + 1) for (x = 0, p = Cell(SMALL_COL); x < 16; ++x) p[x] = tile[x];
  ModTiles(y + 1, out);
}

// row r of the sheet
static void SheetRow(unsigned char r) {
  unsigned int t = first + ((unsigned int)r << 4);
  unsigned char i, *p = Cell(SHEET_COL);
  Clear();
  Fetch(t, p, 128);
  Fetch(t + 8, p + 128, 128);
  if (current >= t && current < t + 16) {
    p = Cell(SHEET_COL + (unsigned char)(current - t));
    for (i = 0; i < 16; ++i) p[i] = ~p[i];
  }
  ModTiles(SHEET_ROW + r, out);
}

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
    else { // a pixel of the selected tile: its colour's
      r = ((y - zy) >> hires) << 1;
      bit = 0x80 >> ((x - zx) >> hires);
      c = (tile[r] & bit ? 1 : 0) | (tile[r + 1] & bit ? 2 : 0);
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

// the sheet's tiles (after first moves), two rows a block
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

// tiles 0-31: the colours, the frame, the selected tile 2x and 1x (after Fetch)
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

// the selected tile 8x and in the footer: "Tile 26/256  $01A0", over 4096 tiles (64 KiB)
// "26/65535  $0001A0" (the footer's text stops where the clock starts)
static void Show(void) {
  unsigned long offset = (unsigned long)current << 4;
  const unsigned char* at = (const unsigned char*)&offset;
  char* end = text;
  unsigned char y;
  Fetch(current, tile, 16);
  if (sgb) {
    SnesTiles();
    for (y = zy; y != zy + (unit << 3); ++y) SnesRow(y);
    ModBackground(MODE, 0); // sent before the footer draws
  }
  else for (y = 0; y < 8; ++y) ZoomRow(y);
  if (count <= 4096) end = ModString(end, S_TILE_N);
  end = PutNumber(end, current);
  *end++ = '/';
  end = PutNumber(end, count);
  end = PutText(end, "  $");
  if (count > 4096) end = PutHex(end, at[2]);
  end = PutHex(end, at[1]);
  end = PutHex(end, at[0]);
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// --- the view ------------------------------------------------------------------------------------

// Start (or Escape): the host's menu (VIEW_MENU), where the view is kept in context; B stays
unsigned char ModuleMain(ViewContext* context) {
  unsigned long tiles = (context->size + 15) >> 4; // the host only opens files with something in them
  unsigned int next, old, top;
  unsigned char key, r;
  count = tiles > 0xFFFF ? 0xFFFF : (unsigned int)tiles;
  first = (unsigned int)context->top;
  current = (unsigned int)context->cursor;
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  hires = sgb && context->hires;
  sheet_rows = sgb ? SGB_SHEET_ROWS : SHEET_ROWS;
  page = sheet_rows << 4;
  if (current < first || current >= first + page) first = current & ~15u; // (from the GB's shorter sheet)
  ModHideBox(); // the host's loading box; hiding it redraws text rows, so before the tiles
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
    ModBackground(MODE, 0); // the map, before anything else draws
    for (r = 0; r < 16; ++r) ((unsigned short*)out)[r] = r < 8 ? greys[r] : 0;
    for (; r < 32; ++r) ((unsigned short*)out)[r] = 0;
    ModBackground(SNES_COLORS, (unsigned short)out);
    SnesSheet();
    Show(); // the tiles and the zoom's rows
    for (r = 0; r < rows; ++r) if (r < zy || r >= zy + (unit << 3)) SnesRow(r);
    ModBackground(MODE, 0);
  }
  else {
    Frame(0, 7);
    Frame(9, 0);
    Show();
    for (r = 0; r < SHEET_ROWS; ++r) SheetRow(r);
  }
  while (1) {
    key = ModKey();
    if (key == KEY_MENU) {
      context->top = first;
      context->cursor = current;
      return VIEW_MENU;
    }
    next = current;
    if (key == KEY_LEFT) { if (next) --next; }
    else if (key == KEY_RIGHT) { if (next + 1 < count) ++next; }
    else if (key == KEY_UP) { if (next >= 16) next -= 16; }
    else if (key == KEY_DOWN) { if (next + 16 < count) next += 16; }
    else if (key == KEY_PAGE_UP) next = next >= page ? next - page : next & 15;
    else if (key == KEY_PAGE_DOWN) next = next + page < count ? next + page : count - 1;
    else if (key == KEY_HOME) next = 0;
    else if (key == KEY_END) next = count - 1;
    if (next == current) continue;
    old = current;
    current = next;
    top = first;
    if (next < first) first = next & ~15u;
    else if (next >= first + page) first = (next & ~15u) - (page - 16);
    if (sgb) { // the selection's rows (its palette), or the whole sheet's tiles and cells
      if (first != top) {
        SnesSheet();
        for (r = 0; r < SGB_SHEET_ROWS; ++r) SnesRow(sy + r);
      }
      else {
        SnesRow(sy + (unsigned char)((old - first) >> 4));
        if ((old - first) >> 4 != (next - first) >> 4) SnesRow(sy + (unsigned char)((next - first) >> 4));
      }
    }
    else if (first != top) for (r = 0; r < SHEET_ROWS; ++r) SheetRow(r);
    else {
      SheetRow((unsigned char)((old - first) >> 4));
      if ((old - first) >> 4 != (next - first) >> 4) SheetRow((unsigned char)((next - first) >> 4));
    }
    Show();
  }
}
