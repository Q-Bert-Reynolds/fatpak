// The tile editor's shared part (modules/tiles.h): TILEVIEW's and TILETOOL's file in PSRAM, its state, the GB's rows.
#include "../tiles.h"
#include "psram.h"

TileMeta m;
ViewContext* v;
unsigned char out[TB_COLS * 16];
unsigned char tile[16];
unsigned int count, current, first;

static const unsigned char doubled[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

void TilesBegin(ViewContext* context) {
  unsigned long tiles = (context->size + 15) >> 4; // the host only opens files with something in them
  unsigned char i, *p = (unsigned char*)&m;
  v = context;
  count = tiles > 0xFFFF ? 0xFFFF : (unsigned int)tiles;
  first = (unsigned int)v->top;
  current = (unsigned int)v->cursor;
  Window(META_BLOCK);
  for (i = 0; i < sizeof(m); ++i) p[i] = v->records ? WINDOW[i] : 0;
}

void TilesKeep(void) {
  unsigned char i, *p = (unsigned char*)&m;
  v->top = first;
  v->cursor = current;
  Window(META_BLOCK);
  for (i = 0; i < sizeof(m); ++i) WINDOW[i] = p[i];
}

unsigned char* TileAt(unsigned int t) {
  Window(TILE_BLOCK + (t >> 5));
  return WINDOW + ((t & 31) << 4);
}

void Fetch(unsigned int t, unsigned char* dest, unsigned char n) {
  unsigned char got = 0, i, *p;
  if (t < count) {
    if (!m.editable) got = ModRead((unsigned long)t << 4, (char*)dest, n);
    else {
      got = count - t >= 8 ? n : (unsigned char)(count - t) << 4;
      if (got > n) got = n;
      p = TileAt(t);
      for (i = 0; i < got; ++i) dest[i] = p[i];
    }
  }
  while (got < n) dest[got++] = 0;
}

void Store(void) {
  unsigned char i, *p = TileAt(current);
  for (i = 0; i < 16; ++i) p[i] = tile[i];
  v->dirty = 1;
}

unsigned char Get(const unsigned char* t, unsigned char x, unsigned char y) {
  unsigned char bit = 0x80 >> x;
  t += y << 1;
  return (t[0] & bit ? 1 : 0) | (t[1] & bit ? 2 : 0);
}

void Set(unsigned char x, unsigned char y, unsigned char c) {
  unsigned char bit = 0x80 >> x, *t = tile + (y << 1);
  t[0] = c & 1 ? t[0] | bit : t[0] & ~bit;
  t[1] = c & 2 ? t[1] | bit : t[1] & ~bit;
}

unsigned char* UndoStep(unsigned char i) {
  Window(UNDO_BLOCK + (i >> 4));
  return WINDOW + ((i & 15) << 5);
}

void Push(void) {
  unsigned char i, *e = UndoStep(m.head);
  e[0] = (unsigned char)current;
  e[1] = current >> 8;
  for (i = 0; i < 16; ++i) e[16 + i] = tile[i];
  m.head = (m.head + 1) & (UNDOS - 1);
  if (m.undos < UNDOS) ++m.undos;
  m.redos = 0;
}

// --- the GB's rows (raw tiles: ModTiles) ---------------------------------------------------------

void Clear(void) {
  unsigned char* p;
  for (p = out; p != out + sizeof(out); ++p) *p = 0;
}

unsigned char* Cell(unsigned char col) { return out + ((unsigned int)col << 4); }

// ORs bits into lines first to first + lines - 1 of both planes of the cell at col (color 3)
static void Edge(unsigned char col, unsigned char bits, unsigned char first_line, unsigned char lines) {
  unsigned char* p = Cell(col) + (first_line << 1);
  while (lines--) { *p++ |= bits; *p++ |= bits; }
}

void Frame(unsigned char row, unsigned char line) {
  unsigned char col;
  Clear();
  for (col = ZOOM; col < ZOOM + 8; ++col) Edge(col, 0xFF, line, 1);
  Edge(ZOOM - 1, 0x01, line, 1);
  Edge(ZOOM + 8, 0x80, line, 1);
  ModTiles(row, out);
}

void Big(unsigned char half) {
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

// the cursor's pixel framed in the colour that stands out on it (black on 0 and 1, white on 2 and 3)
void ZoomRow(unsigned char y) {
  unsigned char x, bit = 0x80, lo, hi, line, ring, *p;
  Clear();
  for (x = 0; x < 8; ++x, bit >>= 1) {
    lo = tile[y << 1] & bit ? 0xFF : 0;
    hi = tile[(y << 1) + 1] & bit ? 0xFF : 0;
    p = Cell(ZOOM + x);
    for (line = 0; line < 8; ++line) {
      ring = x == m.x && y == m.y ? (line == 0 || line == 7 ? 0xFF : 0x81) : 0;
      *p++ = hi ? lo & ~ring : lo | ring;
      *p++ = hi ? hi & ~ring : ring;
    }
  }
  Edge(ZOOM - 1, 0x01, 0, 8);
  Edge(ZOOM + 8, 0x80, 0, 8);
  if (y == BIG_Y || y == BIG_Y + 1) Big(y - BIG_Y);
  if (y == BIG_Y + 1) for (x = 0, p = Cell(SMALL_COL); x < 16; ++x) p[x] = tile[x];
  ModTiles(y + 1, out);
}

void SheetRow(unsigned char r) {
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
