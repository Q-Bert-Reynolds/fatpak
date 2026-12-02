// HEXVIEW: a binary file, read only, 8 bytes a row in hex then as characters (a dim period
// for bytes that don't print); 16 in SGB fullscreen, its 64 columns of 4 px (the whole width). The
// selected byte is highlighted in both. The host (src/browser/hexview.c) opens the file, draws the
// header, sets the 4 px fixed font and styled rows, and passes the file's size. The footer shows the
// selected byte's address, binary and decimal.
#include "../build/modules/sdk.h"
#include "lib/text.h"
#include "view.h"

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
#define WIDE 16 // bytes a row in SGB fullscreen
#define WIDE_CHARS 48 // its first character column: 16 bytes of 3, the last one's space the gap
#define NARROW 8 // and on the GB's 160 px
#define NARROW_LEFT 2 // first hex column: 35 columns of 4 px, about centered
#define NARROW_CHARS (NARROW_LEFT + 27) // first character column, after 8 hex bytes and 4 spaces
#define PLAIN (STYLE_TEXT << 4 | 4) // tile_attrs: style and width
#define DIM (STYLE_MARK << 4 | 4)

static unsigned long size, top, cursor; // byte offsets, top a multiple of per
static unsigned long range[2]; // the scroll bar's: top, of the last top (ModScrollBar)
static unsigned long page; // bytes on screen
static unsigned char per, shift, left, chars, rows; // bytes a row (a power of 2), its log, the columns
static unsigned char bytes[WIDE];
static char text[MAX_ROW_STRIDE + 1], styles[MAX_ROW_STRIDE];

// text row row from the file's bytes at top + row * per (fewer at its end)
static void Row(unsigned char row) {
  unsigned char i, c, col = left, n;
  n = ModRead(top + ((unsigned long)row << shift), (char*)bytes, per);
  for (i = 0; i < MAX_ROW_STRIDE; ++i) { text[i] = ' '; styles[i] = PLAIN; }
  text[MAX_ROW_STRIDE] = 0;
  for (i = 0; i < n; ++i) {
    c = bytes[i];
    PutHex(text + col, c);
    col += 3;
    if (c < ' ' || c > '~') { c = '.'; styles[chars + i] = DIM; }
    text[chars + i] = c;
  }
  ModText(row, 0, text);
  ModStyle(row, styles);
}

static void Page(void) {
  unsigned char row;
  for (row = 0; row < rows; ++row) Row(row);
}

// highlights the byte's hex digits and its character, and shows it in the footer, e.g.
// $0001A4  %11011001  217 (over 16 MiB $01A4F0C2 %11011001 217: the footer's text stops where the clock starts)
static void Show(void) {
  const unsigned char* at = (const unsigned char*)&cursor;
  unsigned char value = 0, bit, col = left, i = at[0] & (per - 1), row = (unsigned char)((cursor - top) >> shift);
  char* end = text;
  ModSelect(row, col + i * 3, col + i * 3 + 2);
  ModSelect(row | MOD_SPAN, chars + i, chars + i + 1);
  ModRead(cursor, (char*)&value, 1);
  *end++ = '$';
  if (size > 0x1000000UL) end = PutHex(end, at[3]); // and single spaces, the clock needs the rest
  end = PutHex(end, at[2]);
  end = PutHex(end, at[1]);
  end = PutHex(end, at[0]);
  *end++ = ' ';
  if (size <= 0x1000000UL) *end++ = ' ';
  *end++ = '%';
  for (bit = 0x80; bit; bit >>= 1) *end++ = value & bit ? '1' : '0';
  *end++ = ' ';
  if (size <= 0x1000000UL) *end++ = ' ';
  *PutNumber(end, value) = 0;
  ModText(MOD_STATUS, 1, text);
}

// Start (or Escape): the host's menu (VIEW_MENU), where the view is kept in context; B stays. The mouse's
// scroll bar (KEY_SCROLL): the rows from where it was let go, the cursor in the same column of the top row
unsigned char ModuleMain(ViewContext* context) {
  unsigned long next, last, first, mask;
  unsigned char key, down;
  if (*(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS) {
    per = WIDE;
    shift = 4;
    left = 0;
    chars = WIDE_CHARS;
  }
  else {
    per = NARROW;
    shift = 3;
    left = NARROW_LEFT;
    chars = NARROW_CHARS;
  }
  mask = ~(unsigned long)(per - 1);
  rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  page = (unsigned long)rows << shift;
  size = context->size;
  last = size - 1; // the host only opens files with a NUL in them
  top = context->top & mask; // (kept from another width: the menu's resolution)
  cursor = context->cursor;
  if (cursor < top || cursor >= top + page) top = cursor & mask;
  Page();
  ModHideBox(); // the host's loading box
  Show();
  while (1) {
    range[0] = top;
    range[1] = size > page ? (last & mask) - (page - per) : 0;
    ModScrollBar(range);
    key = ModKey(); // every frame, 0 for none: redraw only after a move
    if (key == KEY_SCROLL) {
      ModScrollTo(range);
      top = range[0] & mask;
      cursor = top | (cursor & (per - 1));
      if (cursor > last) cursor = last;
      Page();
      Show();
      continue;
    }
    if (key == KEY_MENU) {
      context->top = top;
      context->cursor = cursor;
      return VIEW_MENU;
    }
    next = cursor;
    if (key == KEY_LEFT) { if (next) --next; }
    else if (key == KEY_RIGHT) { if (next < last) ++next; }
    else if (key == KEY_UP) { if (next >= per) next -= per; }
    else if (key == KEY_DOWN) { if ((next | (per - 1)) < last) next = next + per < last ? next + per : last; }
    else if (key == KEY_PAGE_UP) next = next >= page ? next - page : next & (per - 1);
    else if (key == KEY_PAGE_DOWN) next = next + page < last ? next + page : last;
    else if (key == KEY_HOME) next = 0;
    else if (key == KEY_END) next = last;
    if (next == cursor) continue;
    cursor = next;
    first = top;
    if (next < top) first = next & mask;
    else if (next >= top + page) first = (next & mask) - (page - per);
    if (first != top) {
      down = first > top;
      if (first == top + per || first + per == top) { // a row at a time, so the screen ring keeps its drawn rows
        top = first;
        ModScroll(down);
        Row(down ? rows - 1 : 0);
      }
      else {
        top = first;
        Page();
      }
    }
    Show();
  }
}
