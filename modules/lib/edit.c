// The image editors' file (edit.h).
#include "edit.h"
#include "psram.h"
#include "stream.h"
#include "text.h"

static char edit_lines[3 * BOX_STRIDE]; // (statics share one namespace in a module: edit_*)

static void EditSay(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

unsigned char EditSave(ViewContext* v, unsigned int block) {
  ModuleStream* s;
  unsigned int pieces = (unsigned int)((v->size + 255) >> 8), piece, n, i;
  unsigned char result = 0, closed, last = (unsigned char)v->size, *data;
  char* d;
  ModStream(STREAM_SCRATCH, &s); // (the handle and data in the host's scratch: WRAM)
  data = (unsigned char*)(s + 1);
  s->data = (char*)data;
  d = PutText((char*)data, v->dir);
  *d++ = '/';
  PutText(d, v->name)[0] = 0;
  if (!(result = ModStream(STREAM_REPLACE_OPEN, s))) {
    for (piece = 0; piece < pieces; ++piece) {
      n = piece + 1 == pieces && last ? last : 256;
      Window(block + (piece >> 1));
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
  EditSay(!result ? S_SAVED : result == 0xFF ? S_DISK_FULL : S_SD_ERROR);
  return result;
}

unsigned char EditLeave(void) {
  unsigned char sel = 0, key;
  ModString(edit_lines, S_SUB_SAVE);
  ModString(edit_lines + BOX_STRIDE, S_THEME_DISCARD);
  ModString(edit_lines + 2 * BOX_STRIDE, S_THEME_KEEP);
  EditSay(S_TILE_UNSAVED);
  while (1) {
    ModMenu(edit_lines, 3, sel);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) sel = sel ? sel - 1 : 2;
    else if (key == KEY_DOWN) sel = sel == 2 ? 0 : sel + 1;
    else if (key == KEY_ENTER) break;
    else if (key == KEY_BACKSPACE || key == KEY_MENU) {
      sel = EDIT_KEEP;
      break;
    }
  }
  ModHideBox();
  return sel;
}
