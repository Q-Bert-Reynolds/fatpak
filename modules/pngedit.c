// PNGEDIT: the PNG editor's pixel view (lib/pngdoc.h), TILEVIEW's layout in raw tile rows (ModTiles, greys): the
// cursor's cell 8x, each pixel a whole tile, framed, with 2x and 1x copies beside it; below, the image's cells
// around it at their size, 16 a row, the cursor's inverted. The d-pad moves the cursor over the pixels, on into
// the next cell past an edge (the image is one canvas); B held moves a cell at a time. A uses A's tool: the
// pencil paints the pixel the pencil's colour (held, as the cursor moves), the fill the pixels of its value joined
// to it in the cell, the picker takes its colour, then the pencil again. A pixel painted keeps the cell's palette
// (an indexed image), the image's own grey for the shade (greyscale), its alpha. Each cell a stroke changes is an
// undo step. Select: the tool panel (where the cell view is too), Ctrl+Z and Ctrl+Y: PNGDO.MOD's. Start: the
// host's menu (VIEW_MENU). Not in SGB fullscreen (the cell view instead).
#include "lib/pngdoc.h"
#include "lib/text.h"

#define SYS_INFO_SGBFS 4
#define ZOOM 2 // first column of the 8x cell
#define BIG_COL 13 // 2x cell, beside zoom rows BIG_Y and BIG_Y + 1
#define BIG_Y 3
#define SMALL_COL 16 // 1x cell, beside the 2x cell's lower half
#define SHEET_COL 2
#define SHEET_ROW 10
#define SHEET_ROWS (TB_ROWS - 2 - SHEET_ROW) // (the tool panel's 5 rows leave its first)
#define NO_STROKE 0xFFFF

static unsigned char out[TB_COLS * 16], tile[16], mask[8];
static unsigned int pixels[64], stroke;
static unsigned char fx, fy; // the image's cell at the sheet's top left
static char text[32];

static const unsigned char doubled[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static void Say(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

// the cell's tile (as drawn: its shades) into dest
static void Fetch(unsigned char x, unsigned char y, unsigned char* dest) {
  unsigned char i, *p = PngAt(PNG_TILES, (unsigned int)*PngAt(PNG_MAP, PngCellIndex(x, y)) << 4);
  for (i = 0; i < 16; ++i) dest[i] = p[i];
}

// "37,12" (the cursor's pixel in the image), " *" after unsaved edits
static void Footer(void) {
  char* end = PutNumber(text, ((unsigned int)s.x << 3) + s.px);
  *end++ = ',';
  end = PutNumber(end, ((unsigned int)s.y << 3) + s.py);
  if (m->dirty) end = PutText(end, " *");
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// --- The rows (lib/tiles.c's, for a cell) --------------------------------------------------------

static void Clear(void) {
  unsigned char* p;
  for (p = out; p != out + sizeof(out); ++p) *p = 0;
}

static unsigned char* Col(unsigned char col) { return out + ((unsigned int)col << 4); }

static void Edge(unsigned char col, unsigned char bits, unsigned char first_line, unsigned char lines) {
  unsigned char* p = Col(col) + (first_line << 1);
  while (lines--) { *p++ |= bits; *p++ |= bits; }
}

static void Frame(unsigned char row, unsigned char line) { // a row of the 8x cell's frame: line 7 above, 0 below
  unsigned char col;
  Clear();
  for (col = ZOOM; col < ZOOM + 8; ++col) Edge(col, 0xFF, line, 1);
  Edge(ZOOM - 1, 0x01, line, 1);
  Edge(ZOOM + 8, 0x80, line, 1);
  ModTiles(row, out);
}

static void Big(unsigned char half) { // the 2x cell's half
  unsigned char col, line, y, lo, hi, *p;
  for (col = 0; col < 2; ++col) {
    p = Col(BIG_COL + col);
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

// line y of the 8x cell, the cursor's pixel framed in the colour that stands out on it, the copies beside it
static void ZoomRow(unsigned char y) {
  unsigned char x, bit = 0x80, lo, hi, line, ring, *p;
  Clear();
  for (x = 0; x < 8; ++x, bit >>= 1) {
    lo = tile[y << 1] & bit ? 0xFF : 0;
    hi = tile[(y << 1) + 1] & bit ? 0xFF : 0;
    p = Col(ZOOM + x);
    for (line = 0; line < 8; ++line) {
      ring = x == s.px && y == s.py ? (line == 0 || line == 7 ? 0xFF : 0x81) : 0;
      *p++ = hi ? lo & ~ring : lo | ring;
      *p++ = hi ? hi & ~ring : ring;
    }
  }
  Edge(ZOOM - 1, 0x01, 0, 8);
  Edge(ZOOM + 8, 0x80, 0, 8);
  if (y == BIG_Y || y == BIG_Y + 1) Big(y - BIG_Y);
  if (y == BIG_Y + 1) for (x = 0, p = Col(SMALL_COL); x < 16; ++x) p[x] = tile[x];
  ModTiles(y + 1, out);
}

static void SheetRow(unsigned char r) { // the image's cells in row fy + r, from fx, the cursor's inverted
  unsigned char c, i, x, y = fy + r, *p;
  Clear();
  for (c = 0; c < 16 && y < s.rows; ++c) {
    x = fx + c;
    if (x >= s.cols) break;
    p = Col(SHEET_COL + c);
    Fetch(x, y, p);
    if (x == s.x && y == s.y) for (i = 0; i < 16; ++i) p[i] = ~p[i];
  }
  ModTiles(SHEET_ROW + r, out);
}

static void Zoom(void) {
  unsigned char y;
  Fetch(s.x, s.y, tile);
  for (y = 0; y < 8; ++y) ZoomRow(y);
}

static void Sheet(void) {
  unsigned char r;
  for (r = 0; r < SHEET_ROWS; ++r) SheetRow(r);
}

// the sheet's top left, so the cursor's cell is on it (1 if it moved)
static unsigned char Place(void) {
  unsigned char x = fx, y = fy;
  if (s.x < fx) fx = s.x;
  else if (s.x >= fx + 16) fx = s.x - 15;
  if (s.y < fy) fy = s.y;
  else if (s.y >= fy + SHEET_ROWS) fy = s.y - (SHEET_ROWS - 1);
  return x != fx || y != fy;
}

// --- Editing -------------------------------------------------------------------------------------

// the cell's pixels written back: its tile made again, the 8x cell and its sheet row drawn
static void Changed(void) {
  PngCell(s.x, s.y, pixels, 1);
  PngRefresh(s.x, s.y);
  Zoom();
  SheetRow(s.y - fy);
  Footer();
}

static unsigned char At(unsigned char x, unsigned char y) { return (y << 3) + x; } // a pixel in pixels

// the pixels of the cursor's value joined to it (not diagonally) in the pencil's colour
static void Fill(unsigned int paint) {
  unsigned char x, y, bit, more = 1;
  unsigned int from = pixels[At(s.px, s.py)];
  for (y = 0; y < 8; ++y) mask[y] = 0;
  mask[s.py] = 0x80 >> s.px;
  while (more)
    for (more = y = 0; y < 8; ++y)
      for (x = 0, bit = 0x80; x < 8; ++x, bit >>= 1)
        if (!(mask[y] & bit) && pixels[At(x, y)] == from &&
            ((mask[y] & (bit << 1 | bit >> 1)) || (y && (mask[y - 1] & bit)) || (y < 7 && (mask[y + 1] & bit)))) {
          mask[y] |= bit;
          more = 1;
        }
  for (y = 0; y < 8; ++y)
    for (x = 0, bit = 0x80; x < 8; ++x, bit >>= 1)
      if (mask[y] & bit) pixels[At(x, y)] = paint;
}

// A's tool at the cursor
static void Use(void) {
  unsigned int k = PngCellIndex(s.x, s.y), paint, here;
  PngCell(s.x, s.y, pixels, 0);
  here = pixels[At(s.px, s.py)];
  if (s.tool == PNG_PICKER) {
    s.color = 3 - PngShade((unsigned char)here);
    s.tool = PNG_PENCIL;
    return;
  }
  paint = PngPaint(here, *PngAt(PNG_ATTR, k) & 7, s.color);
  if (paint == here) return;
  if (stroke != k) { // a stroke's first change in the cell
    PngPush(s.x, s.y, 0);
    stroke = k;
  }
  if (s.tool == PNG_FILL) Fill(paint);
  else pixels[At(s.px, s.py)] = paint;
  Changed();
}

unsigned char ModuleMain(MapContext* context) {
  const unsigned char* buttons = (const unsigned char*)ModDriver(0x44);
  unsigned char key, step, was, result;
  unsigned int cx, cy;
  PngBegin(context);
  if ((result = PngDispatch())) {
    PngKeep();
    return result;
  }
  if (*(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS) { // the cell view there
    s.view = PNG_CELL_TOOLS;
    PngKeep();
    return PngView();
  }
  stroke = NO_STROKE;
  ModBackground(0, 0); // the text rows back (from the cell view)
  ModHideBox();
  Place();
  Frame(0, 7);
  Frame(9, 0);
  Zoom();
  Sheet();
  Footer();
  while (1) {
    key = ModKey();
    if (!key) continue;
    if (key == KEY_MENU) {
      result = VIEW_MENU;
      break;
    }
    s.request = key == KEY_UNDO ? PNG_ASK_UNDO : key == KEY_REDO ? PNG_ASK_REDO : key == KEY_INFO ? PNG_ASK_PANEL : 0;
    if (s.request) {
      m->run = s.request == PNG_ASK_PANEL ? MAP_PNG_TOOL : MAP_PNG_DO; // (s.panel 0: the view after)
      result = MAP_RUN;
      break;
    }
    if (key == KEY_ENTER) {
      stroke = NO_STROKE; // (A's press starts a stroke)
      Use();
      continue;
    }
    step = *buttons & PADF_B ? 8 : 1;
    cx = ((unsigned int)s.x << 3) | s.px;
    cy = ((unsigned int)s.y << 3) | s.py;
    if (key == KEY_LEFT) { if (cx >= step) cx -= step; }
    else if (key == KEY_RIGHT) { if (cx + step < png.width) cx += step; }
    else if (key == KEY_UP) { if (cy >= step) cy -= step; }
    else if (key == KEY_DOWN) { if (cy + step < png.height) cy += step; }
    else continue;
    was = s.py;
    if ((unsigned char)(cx >> 3) != s.x || (unsigned char)(cy >> 3) != s.y) { // another cell
      key = s.y; // (its sheet rows)
      s.x = cx >> 3;
      s.y = cy >> 3;
      s.px = cx & 7;
      s.py = cy & 7;
      if (Place()) Sheet();
      else {
        SheetRow(key - fy);
        if (key != s.y) SheetRow(s.y - fy);
      }
      Zoom();
    }
    else {
      s.px = cx & 7;
      s.py = cy & 7;
      ZoomRow(was);
      if (was != s.py) ZoomRow(s.py);
    }
    Footer();
    if (s.tool == PNG_PENCIL && (*buttons & PADF_A)) Use(); // a stroke
  }
  if (result == VIEW_MENU) m->run = MAP_PNG_EDIT;
  PngKeep();
  return result;
}
