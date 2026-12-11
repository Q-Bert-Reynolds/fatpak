// The image editors' tool panel (tools.h): its rows as raw tiles, the highlight's moves.
#include "tools.h"
#define TOOL_ICONS_DATA
#include "tool_icons.h"

static unsigned char tools_art[64]; // a button's, as ToolsButton draws it (statics share one namespace in a module: Tools*)

static const unsigned char* ToolsEntries(const Tools* t, unsigned char row) { return t->layout + (row ? TOOLS_ENTRIES : 0); }

unsigned char ToolsId(const Tools* t) { return ToolsEntries(t, t->row)[t->index]; }

// the column entry i of a layout row starts at
static unsigned char ToolsColumn(const unsigned char* e, unsigned char i) {
  unsigned char c = 0;
  while (i--) c += *e++ == TOOL_GAP ? 1 : 2;
  return c;
}

void ToolsIcon(unsigned char icon, unsigned char* a) {
  const unsigned char* p = tool_icons + ((unsigned int)icon << 5);
  unsigned char y, half, *q;
  for (y = 0; y < 16; ++y)
    for (half = 0; half < 2; ++half) {
      q = a + ((((y >> 3) << 1) | half) << 4) + ((y & 7) << 1);
      q[0] = q[1] = *p++;
    }
}

// an active button's frame: its outermost pixels
static void ToolsFrame(unsigned char* a) {
  unsigned char i;
  for (i = 0; i < 16; ++i) {
    a[i] |= 0x80;
    a[32 + i] |= 0x80;
    a[16 + i] |= 0x01;
    a[48 + i] |= 0x01;
  }
  for (i = 0; i < 2; ++i) a[i] = a[16 + i] = a[46 + i] = a[62 + i] = 0xFF;
}

void ToolsRow(Tools* t, unsigned char r, unsigned char* out) {
  unsigned char i, k, id, lit, *p = out, *a;
  const unsigned char* e;
  for (a = out; a != out + TB_COLS * 16; ++a) *a = 0;
  if (!r) { // the separator: the row's top line
    for (k = 0; k < TB_COLS; ++k) out[k << 4] = out[(k << 4) + 1] = 0xFF;
    return;
  }
  --r;
  e = ToolsEntries(t, r >> 1);
  for (k = 0; k < TOOLS_ENTRIES; ++k) {
    id = e[k];
    if (id == TOOL_GAP) {
      p += 16;
      continue;
    }
    lit = (r >> 1) == t->row && k == t->index;
    if (!ToolsButton(id, lit, tools_art)) lit = 0;
    if (ToolsActive(id)) ToolsFrame(tools_art);
    a = tools_art + ((r & 1) << 5);
    for (i = 0; i < 32; ++i) *p++ = lit ? ~a[i] : a[i];
  }
}

unsigned int ToolsKey(Tools* t, unsigned char key) {
  const unsigned char* e = ToolsEntries(t, t->row);
  unsigned char old = t->row, i = t->index, col, k;
  if (key == KEY_ENTER) return ToolsId(t);
  if (key == KEY_LEFT || key == KEY_RIGHT) {
    do i = key == KEY_LEFT ? (i ? i - 1 : TOOLS_ENTRIES - 1) : (i == TOOLS_ENTRIES - 1 ? 0 : i + 1);
    while (e[i] == TOOL_GAP);
    t->index = i;
  }
  else if (key == KEY_UP || key == KEY_DOWN) { // the other row's button at the same column, or the last before it
    col = ToolsColumn(e, i);
    t->row ^= 1;
    e = ToolsEntries(t, t->row);
    for (k = i = 0; k < TOOLS_ENTRIES; ++k) if (e[k] != TOOL_GAP && ToolsColumn(e, k) <= col) i = k;
    t->index = i;
  }
  else return TOOL_NONE;
  return (unsigned int)((1 << old) | (1 << t->row)) << 8 | TOOL_NONE;
}
