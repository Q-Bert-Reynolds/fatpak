// Text fields for modules (field.h).
#include "../../build/modules/sdk.h"
#include "field.h"
#include "psram.h"

#define FIELD_PIXELS (TB_WIDTH - FIELD_RIGHT_WIDTH - 3) // a row's room for the icon and text, the close button after
#define STATUS_PIXELS 100 // the status bar's, beside the clock
#define HISTORY_SLOT_SHIFT 7 // 128 bytes a state, 4 a block
#define HISTORY_MASK 63

static char out[MAX_ROW_STRIDE + 1];
static unsigned char widths[FIELD_MAX];

// column of pos in the row (the icon and a space before the text), within the part shown (left to end)
static unsigned char Column(unsigned char pos, unsigned char left, unsigned char end) {
  if (pos < left) pos = left;
  else if (pos > end) pos = end;
  return pos - left + 2;
}

// icon, a space, then the text's part that fits around the cursor, or the hint (a string) in dim ink while it's
// empty; FIELD_CLOSE: the close button at the right edge (FIELD_ON_CLOSE: highlighted). Its cursor and selection go
// to ModField (FIELD_ACTIVE; else none), or in the status bar a _ at the cursor
void FieldDraw(unsigned char row, Field* f, unsigned char icon, unsigned int hint, unsigned char flags) {
  char one[2], *p = out + 2;
  unsigned char i, left = f->left, end = 0, caret = f->caret, close = 0;
  unsigned int used = 0, room;
  out[0] = icon;
  out[1] = ' ';
  out[2] = 0;
  room = (flags & FIELD_STATUS ? STATUS_PIXELS : FIELD_PIXELS) - ModWidth(out);
  if (!f->length) {
    *p++ = FIELD_DIM;
    p = ModString(p, hint);
    left = 0;
  }
  else {
    one[1] = 0;
    for (i = 0; i < f->length; ++i) {
      one[0] = f->text[i];
      widths[i] = ModWidth(one);
    }
    if (left > caret) left = caret;
    for (i = left; i < caret; ++i) used += widths[i];
    while (used > room) used -= widths[left++]; // the cursor shown
    for (end = caret; end < f->length && used + widths[end] <= room; ++end) used += widths[end]; // the rest after it
    while (left && used + widths[left - 1] <= room) used += widths[--left]; // and before it, if that fits
    for (i = left; i < end; ++i) {
      if (i == caret && (flags & FIELD_STATUS)) *p++ = '_';
      *p++ = f->text[i];
    }
    if (end == caret && (flags & FIELD_STATUS)) *p++ = '_';
  }
  f->left = left;
  if (flags & FIELD_CLOSE) {
    *p++ = FIELD_RIGHT;
    if (flags & FIELD_ON_CLOSE) close = p - out;
    *p++ = ICON_CLOSE;
  }
  *p = 0;
  ModText(row, row == MOD_STATUS, out);
  if (!(flags & FIELD_STATUS))
    ModField(row, flags & FIELD_ACTIVE ? Column(caret, left, end) | (unsigned int)Column(f->anchor, left, end) << 8
                                       : 0xFF | (unsigned int)close << 8);
}

// the fields as they are into history slot index (or out of it, index | 0x100): their text and cursor, and which
// has it, returned. The window goes back to the host's (the text buffer's blocks: their low byte only)
static unsigned char Keep(Field* fields, unsigned char count, unsigned char active, unsigned int index) {
  unsigned char* slot = WINDOW + ((index & 3) << HISTORY_SLOT_SHIFT);
  unsigned char* bytes = (unsigned char*)fields;
  unsigned char i, n = count == 2 ? 2 * sizeof(Field) : sizeof(Field); // (one or two: no multiply helper)
  unsigned int window = *(volatile unsigned int*)0xBD02;
  Window(NAME_HISTORY_BLOCK + ((index >> 2) & 15));
  if (index & 0x100) {
    for (i = 0; i < n; ++i) bytes[i] = slot[i];
    active = slot[n];
  }
  else {
    for (i = 0; i < n; ++i) slot[i] = bytes[i];
    slot[n] = active;
  }
  Window(window);
  return active;
}

void FieldStart(FieldHistory* h, Field* fields, unsigned char count, unsigned char active) {
  h->current = h->first = h->last = 0;
  Keep(fields, count, active, 0);
}

void FieldPush(FieldHistory* h, Field* fields, unsigned char count, unsigned char active) {
  h->current = (h->current + 1) & HISTORY_MASK;
  if (h->current == h->first) h->first = (h->first + 1) & HISTORY_MASK; // (the oldest goes)
  h->last = h->current;
  Keep(fields, count, active, h->current);
}

unsigned char FieldUndo(FieldHistory* h, Field* fields, unsigned char count, unsigned char redo) {
  if (h->current == (redo ? h->last : h->first)) return 0xFF;
  h->current = (h->current + (redo ? 1 : HISTORY_MASK)) & HISTORY_MASK;
  return Keep(fields, count, 0, h->current | 0x100);
}
