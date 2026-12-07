// Shared single-line editing, without panel rendering or undo storage.
#include "../../build/modules/sdk.h"
#include "field.h"

void FieldSet(Field* f, const char* text, unsigned char length) {
  unsigned char i;
  for (i = 0; i < length; ++i) f->text[i] = text[i];
  f->text[length] = 0;
  f->length = f->caret = length;
  f->anchor = f->left = 0;
}

// the text from start to end taken out, the cursor there
static void Cut(Field* f, unsigned char start, unsigned char end) {
  unsigned char i, n = end - start;
  for (i = start; i + n <= f->length; ++i) f->text[i] = f->text[i + n];
  f->length -= n;
  f->caret = f->anchor = start;
}

// arrows, Home and End (with Shift: selecting), Ctrl+A, Backspace and Delete, and the characters typed (over the
// selection): FIELD_MOVED or FIELD_EDITED, 0 for another key
unsigned char FieldKey(Field* f, unsigned char key, unsigned char mods) {
  unsigned char start = f->caret < f->anchor ? f->caret : f->anchor, end = f->caret ^ f->anchor ^ start, pos, i;
  if (mods & KB_MOD_CTRL) {
    if ((key | 0x20) != 'a') return 0;
    f->anchor = 0;
    f->caret = f->length;
    return FIELD_MOVED;
  }
  if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_HOME || key == KEY_END) {
    if (!(mods & KB_MOD_SHIFT) && start != end && key <= KEY_RIGHT) pos = key == KEY_LEFT ? start : end;
    else if (key == KEY_LEFT) pos = f->caret ? f->caret - 1 : 0;
    else if (key == KEY_RIGHT) pos = f->caret < f->length ? f->caret + 1 : f->length;
    else pos = key == KEY_HOME ? 0 : f->length;
    f->caret = pos;
    if (!(mods & KB_MOD_SHIFT)) f->anchor = pos;
    return FIELD_MOVED;
  }
  if (key == KEY_BACKSPACE || key == KEY_DELETE) {
    if (start == end) {
      if (key == KEY_BACKSPACE) {
        if (!start) return 0;
        --start;
      }
      else if (end == f->length) return 0;
      else ++end;
    }
    Cut(f, start, end);
    return FIELD_EDITED;
  }
  if (key < ' ' || (key >= 0x7F && key < 0xA0) || f->length - (end - start) >= FIELD_MAX) return 0;
  Cut(f, start, end);
  for (i = ++f->length; i > start; --i) f->text[i] = f->text[i - 1];
  f->text[start] = key;
  f->caret = f->anchor = start + 1;
  return FIELD_EDITED;
}

