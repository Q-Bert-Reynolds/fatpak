// BROWSER.MOD: the file browser's list (src/browser/browse.h). Up, down, page up/down, home, end and the
// mouse move; Enter, Right or A opens (a folder here, a file through the host); Left, Backspace or B goes up a
// folder; Start (and Escape), Select and F1 are the host's: the menu, INFO, help. Paths start with / ("" is the
// root). Each row's kind is kept here: the screen's rows are the list's only copy of the names.
#include "../build/modules/sdk.h"
#include "../src/browser/browse.h"
#include "../src/browser/viewer.h"

#define LIST_ALL    0xFFFF
#define KIND_UP     0
#define KIND_FOLDER 1
#define KIND_FILE   2
#define KIND_NONE   3
#define PATH_SHOWN  30 // the header's path: its last characters

static BrowseContext* c;
static unsigned int count; // entries, with .. below the root
static unsigned char result; // FRESULT of listing the folder or reading an entry
static unsigned char kinds[MAX_SCREEN_ROWS];
static char line[MAX_ROW_STRIDE + 1];
static unsigned long range[2]; // the scroll bar's

// code page 850's $80-$FF in Latin-1 (src/browser/charset.c's, ? where it has none)
static const unsigned char cp850[128] = {
  0xC7,0xFC,0xE9,0xE2,0xE4,0xE0,0xE5,0xE7,0xEA,0xEB,0xE8,0xEF,0xEE,0xEC,0xC4,0xC5,
  0xC9,0xE6,0xC6,0xF4,0xF6,0xF2,0xFB,0xF9,0xFF,0xD6,0xDC,0xF8,0xA3,0xD8,0xD7,0x3F,
  0xE1,0xED,0xF3,0xFA,0xF1,0xD1,0xAA,0xBA,0xBF,0xAE,0xAC,0xBD,0xBC,0xA1,0xAB,0xBB,
  0x3F,0x3F,0x3F,0x3F,0x3F,0xC1,0xC2,0xC0,0xA9,0x3F,0x3F,0x3F,0x3F,0xA2,0xA5,0x3F,
  0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0xE3,0xC3,0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0xA4,
  0xF0,0xD0,0xCA,0xCB,0xC8,0x3F,0xCD,0xCE,0xCF,0x3F,0x3F,0x3F,0x3F,0xA6,0xCC,0x3F,
  0xD3,0xDF,0xD4,0xD2,0xF5,0xD5,0xB5,0xFE,0xDE,0xDA,0xDB,0xD9,0xFD,0xDD,0xAF,0xB4,
  0xAD,0xB1,0x3F,0xBE,0xB6,0xA7,0xF7,0xB8,0xB0,0xA8,0xB7,0xB9,0xB3,0xB2,0x3F,0xA0};

// a name (code page 850) in Latin-1, at most n chars, returns the end (no 0)
static char* Latin1(char* dest, const char* text, unsigned char n) {
  unsigned char ch;
  while ((ch = *text++) && n--) *dest++ = ch >= 0x80 ? cp850[ch - 0x80] : ch;
  return dest;
}
static unsigned char Length(const char* text) {
  unsigned char n = 0;
  while (text[n]) ++n;
  return n;
}

// lists the folder (".." below the root, folders, then files), returns the index of the folder named
// c->find in it, else 0; result is set if it can't be read
static unsigned int ListFolder(unsigned char moved) {
  unsigned char up = c->path[0] != 0, i = 0;
  count = 0;
  // a new folder: a cold boot comes back to it (before the list: it writes through FileList's marks); the
  // host wrote the first one, so a run's start doesn't write the card again (about 10 frames)
  if (moved) ModSession(c->path, 0);
  if ((result = ModList(c->path, c->find[0] ? c->find : 0))) return 0;
  if (c->dir) while ((c->dir[i] = c->path[i])) ++i; // (a new text's folder, as Save As starts in)
  count = c->counts[0] + up;
  if (!c->find[0] || c->counts[1] == 0xFFFF) return 0;
  c->find[0] = 0;
  return c->counts[1] + up;
}

// the entry at index into the host's entry, returns its kind, or 0xFF and sets result if it can't be read
static unsigned char ListEntry(unsigned int index) {
  if (c->path[0] && !index--) {
    c->entry->name[0] = c->entry->name[1] = '.';
    c->entry->name[2] = 0;
    return KIND_UP;
  }
  if ((result = ModEntry(index, c->entry))) return 0xFF;
  return c->entry->dir ? KIND_FOLDER : KIND_FILE;
}

// rows row to end from the top row's entry, stops if an entry can't be read
static void ListRows(unsigned char row, unsigned char end) {
  unsigned char kind;
  char* dest;
  for (; row < end; ++row) {
    kinds[row] = KIND_NONE;
    dest = line;
    if (c->first + row < count) {
      if ((kind = ListEntry(c->first + row)) == 0xFF) return;
      dest = Latin1(line, c->entry->name, c->stride - 3);
      if (kind == KIND_FOLDER) *dest++ = '/';
      kinds[row] = kind;
    }
    *dest = 0;
    ModText(row, 1, line);
  }
}

// one row's scroll (down: the top went down by one), only the new row read and drawn
static void ScrollList(unsigned char down) {
  unsigned char i;
  ModScroll(down);
  if (down) for (i = 0; i < c->rows - 1; ++i) kinds[i] = kinds[i + 1];
  else for (i = c->rows - 1; i; --i) kinds[i] = kinds[i - 1];
  i = down ? c->rows - 1 : 0;
  ListRows(i, i + 1);
}

// the header: path (row's folder added if it isn't 0xFF), its end if it's long
static void Header(unsigned char row) {
  char* end = line;
  unsigned char length;
  end = Latin1(line, c->path, PATH_SIZE);
  if (row != 0xFF) {
    *end++ = '/';
    end = Latin1(end, c->entry->name, FS_NAME_SIZE);
  }
  else if (!c->path[0]) *end++ = '/';
  *end = 0;
  length = (unsigned char)(end - line);
  end = line;
  if (length > PATH_SHOWN) {
    end += length - PATH_SHOWN - 3;
    end[0] = end[1] = end[2] = '.';
  }
  ModText(TB_ROWS, 1, end);
}
static void Bars(void) {
  Header(0xFF);
  ModString(line, S_BROWSER_HINT);
  ModText(TB_ROWS + 1, 1, line);
}
// the header, an empty status bar and the Loading box, before the folder is read
static void Loading(unsigned char row) {
  Header(row);
  line[0] = 0;
  ModText(TB_ROWS + 1, 1, line);
  ModString(line, S_LOADING);
  ModBox(line);
}

// a string in the status bar until a key
static void Message(unsigned int id) {
  ModHideBox();
  ModString(line, id);
  ModText(TB_ROWS + 1, 1, line);
  ModDraw();
  while (!ModWait());
}

// the selection's path: the folder, /, its name (the entry read); 0 if it doesn't fit in size
static unsigned char Join(unsigned char size) {
  char* dest = c->path + c->length;
  const char* name = c->entry->name;
  if (!--size) return 0;
  *dest++ = '/';
  while (*name) {
    if (!--size) return 0;
    *dest++ = *name++;
  }
  *dest = 0;
  return 1;
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int drawn = LIST_ALL, selected;
  unsigned char key, row, kind, view = VIEW_AUTO, start;
  c = context;
  start = c->start;
  c->length = Length(c->path);
  Loading(0xFF);
  ListFolder(0);
  selected = c->selected; // (back from a request: the same place)
  if (selected >= count) selected = count ? count - 1 : 0;
  while (1) {
    if (result) {
      if (!c->path[0]) { // can't read the card
        c->result = result;
        return BROWSE_ERROR;
      }
      c->path[0] = 0; // the folder is gone: the root
      c->length = 0;
      Loading(0xFF);
      selected = ListFolder(1);
      drawn = LIST_ALL;
      continue;
    }
    if (selected < c->first) c->first = selected;
    else if (selected >= c->first + c->rows) c->first = selected - c->rows + 1;
    if (c->first != drawn) {
      if (drawn != LIST_ALL && c->first == drawn + 1) ScrollList(1);
      else if (drawn != LIST_ALL && c->first + 1 == drawn) ScrollList(0);
      else ListRows(0, c->rows);
      ModHideBox();
      drawn = c->first;
      if (result) continue;
    }
    row = (unsigned char)(selected - c->first);
    c->selected = selected;
    c->row = row;
    Bars();
    ModSelect(count ? row : 0xFF, 0, 0xFF);
    if (start == BROWSE_RENAME) { // AskName's turn, on this row
      if (ListEntry(selected) == 0xFF) continue;
      Join(FS_NAME_SIZE + 1);
      return BROWSE_RENAME;
    }
    if (start == BROWSE_ACT) {
      key = KEY_ENTER;
      view = c->view;
    }
    else {
      view = VIEW_AUTO;
      ModDraw(); // once: ModWait doesn't (in SGB fullscreen each draw compares the whole screen)
      do {
        range[0] = c->first;
        range[1] = count > c->rows ? count - c->rows : 0;
        ModScrollBar(range);
      } while (!(key = ModWait()));
    }
    start = BROWSE_LIST;
    kind = count ? kinds[row] : KIND_FILE;
    if (key >= KEY_MOUSE_ROW) selected = c->first + (unsigned char)(key - KEY_MOUSE_ROW);
    else if (key == KEY_SCROLL) { // the selection on the same row
      ModScrollTo(range);
      c->first = (unsigned int)range[0];
      selected = c->first + row;
      if (selected >= count) selected = count ? count - 1 : 0;
    }
    else if (key == KEY_UP && selected) --selected;
    else if (key == KEY_DOWN && selected + 1 < count) ++selected;
    else if (key == KEY_PAGE_UP) selected = selected > c->rows ? selected - c->rows : 0;
    else if (key == KEY_PAGE_DOWN && count) selected = selected + c->rows < count ? selected + c->rows : count - 1;
    else if (key == KEY_HOME) selected = 0;
    else if (key == KEY_END && count) selected = count - 1;
    else if ((key == KEY_ENTER || key == KEY_RIGHT) && count && kind != KIND_UP) {
      if (ListEntry(selected) == 0xFF) continue; // its full name
      if (kind == KIND_FOLDER) Loading(row);
      if (c->entry->dir) {
        if (Join(PATH_SIZE - c->length)) {
          c->length = Length(c->path);
          selected = ListFolder(1);
          drawn = LIST_ALL;
        }
        else {
          c->path[c->length] = 0;
          Message(S_PATH_TOO_LONG);
        }
      }
      else {
        Join(FS_NAME_SIZE + 1);
        c->view = view;
        return BROWSE_OPEN;
      }
    }
    else if (c->path[0] && (key == KEY_LEFT || key == KEY_BACKSPACE ||
                            ((key == KEY_ENTER || key == KEY_RIGHT) && count && kind == KIND_UP))) {
      while (c->path[--c->length] != '/');
      for (key = 0; (c->find[key] = c->path[c->length + 1 + key]); ++key); // its name

      c->path[c->length] = 0;
      Loading(0xFF);
      selected = ListFolder(1); // back on the folder it came from
      drawn = LIST_ALL;
    }
    else if (key == KEY_MENU || key == KEY_F1 || key == KEY_INFO) {
      c->entry->name[0] = 0;
      if (count && kind != KIND_UP && ListEntry(selected) == 0xFF) continue;
      if (key == KEY_INFO && !c->entry->name[0]) continue;
      return key == KEY_F1 ? BROWSE_HELP : key == KEY_INFO ? BROWSE_INFO : BROWSE_MENU;
    }
  }
}
