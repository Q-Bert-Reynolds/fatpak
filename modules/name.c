// NAME.MOD: AskName (src/editor/name.c), SAVE AS's and the theme's name after a prompt in the header, or the
// browser's RENAME on the file's row; typed, or with the pad's on-screen keyboard (ModInput). Enter takes it, Escape,
// Start or Backspace with nothing typed cancels. Ctrl+Z and Ctrl+Y (Ctrl+Shift+Z) undo and redo each change, from a
// ring of 64 in NAME_HISTORY_BLOCK's 16 blocks. Returns 0 if it's cancelled, 1 if it changed, 2 if it didn't.
#include "../build/modules/sdk.h"
#include "../src/editor/ask_name.h"
#include "lib/psram.h"
#include "lib/text.h"

static char text[MAX_ROW_STRIDE + 1];
static unsigned int window; // the PSRAM window as the host had it (the text buffer's blocks: their low byte only)

// the name into the history's slot index, or out of it (index | 0x100)
static void History(char* name, unsigned int index) {
  char* slot = (char*)WINDOW + ((index & 3) << 7);
  unsigned char i;
  Window(NAME_HISTORY_BLOCK + ((index >> 2) & 15));
  if (index & 0x100) for (i = 0; (name[i] = slot[i]); ++i);
  else for (i = 0; (slot[i] = name[i]); ++i);
  Window(window);
}

// whether c can be in a file name
static unsigned char NameChar(unsigned char c) {
  if (c < ' ' || (c >= 0x7F && c < 0xA0)) return 0;
  return c != '/' && c != 0x5C && c != ':' && c != '*' && c != '?' && c != '"' && c != '<' && c != '>' && c != '|';
}

unsigned char ModuleMain(NameContext* c) {
  char* name = c->name;
  char* end;
  unsigned int event;
  unsigned char length, bytes, fit, i, key, current = 0, first = 0, last = 0, changed = 0;
  window = *(volatile unsigned int*)0xBD02;
  History(name, 0);
  while (1) {
    for (length = bytes = 0; name[length]; ++length) bytes += (unsigned char)name[length] >= 0x80 ? 2 : 1;
    end = c->prompt != NO_PROMPT ? ModString(text, c->prompt) : text;
    fit = (unsigned char)(c->stride - 2 - (end - text)); // the name's last characters that fit, and the _
    if (fit > 31) fit = 31;
    for (i = length > fit ? length - fit : 0; i < length; ++i) *end++ = name[i];
    *end++ = '_';
    *end = 0;
    if (c->prompt == NO_PROMPT) ModText(c->row, 1, text);
    else {
      ModText(c->bars ? MOD_HEADER : 0, c->bars, text);
      if (c->status[0]) ModText(MOD_STATUS, 1, c->status);
    }
    do {
      event = ModInput();
      key = (unsigned char)event;
      if (event & ((unsigned int)KB_MOD_CTRL << 8)) {
        if (key == 'z' || key == 'Z') key = event & ((unsigned int)KB_MOD_SHIFT << 8) ? KEY_REDO : KEY_UNDO;
        else key = key == 'y' || key == 'Y' ? KEY_REDO : 0;
      }
    } while (!key);
    if (key == KEY_ENTER && length) break;
    if (key == KEY_ESCAPE || key == KEY_MENU || (key == KEY_BACKSPACE && !length)) return 0;
    if (key == KEY_UNDO || key == KEY_REDO) {
      if (key == KEY_UNDO && current != first) current = (current - 1) & 63;
      else if (key == KEY_REDO && current != last) current = (current + 1) & 63;
      History(name, 0x100u | current);
      continue;
    }
    if (key == KEY_BACKSPACE) --length;
    else if (bytes + (key >= 0x80 ? 2 : 1) <= FS_NAME_SIZE - 1 && NameChar(key)) name[length++] = key;
    else continue;
    name[length] = 0;
    current = (current + 1) & 63;
    if (current == first) first = (first + 1) & 63;
    last = current;
    History(name, current);
    changed = 1;
  }
  return changed ? 1 : 2;
}
