// BROWSER.MOD: the file browser's list (src/browser/browse.h). Up, down, page up/down, home, end and the
// mouse move; Enter, Right or A opens (a folder here, a file through the host); Left, Backspace or B goes up a
// folder; Start (and Escape) is the menu (here: what needs the host goes back to it), Select and F1 are the
// host's: terminal, help; a character typed is EDIT > FIND's (SEARCH.MOD's, the host's), whose filter is listed
// here until B. Paths start with / ("" is the root). Each row's kind is kept here: the screen's rows are
// the list's only copy of the names. A viewer's Start runs it for the menu alone (BROWSE_START_MENU).
#include "../build/modules/sdk.h"
#include "../src/browser/browse.h"
#include "../src/browser/viewer.h"
#include "lib/psram.h"

#define LIST_ALL    0xFFFF
#define KIND_UP     0
#define KIND_FOLDER 1
#define KIND_FILE   2
#define KIND_NONE   3
#define PATH_SHOWN  30 // the header's path: its last characters
#define PICK_BACK   0xFE // Pick's B or Backspace
#define PICK_CANCEL 0xFF // its Start or Escape

static BrowseContext* c;
static unsigned int count; // entries, with .. below the root
static unsigned char result; // FRESULT of listing the folder or reading an entry
static unsigned char kinds[MAX_SCREEN_ROWS];
static char line[MAX_ROW_STRIDE + 1];
static unsigned long range[2]; // the scroll bar's
static char lines[BOX_STRIDE * 6]; // the menu's (the map's FILE has 6), and Sort's record (never at once)
#define sort_key ((unsigned char*)lines)
static unsigned int entries, folders; // listed (no ..), and how many are folders, which come first
static unsigned int total; // the folder's entries (no ..)
static unsigned char order; // the SORT_* key the list is in, 0 the folder's own
static unsigned char listed; // the list is SORT_ORDER's (sorted or filtered), else the folder's
static char filter[FILTER_MAX + 1]; // EDIT > FIND's text (SEARCH.MOD's, at SORT_META + FILTER_TEXT), "" none
static unsigned char filter_length, search; // search: EDIT > FIND chose it (Menu)
static const unsigned int gaps[] = {701, 301, 132, 57, 23, 10, 4, 1}; // Shellsort's (Ciura's)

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

// SETTINGS > SORT. Each entry's record at SORT_BLOCK: 0 for a folder (they stay first) or 1, its key (the
// name in capitals and a 0, at most 28 characters; for TYPE a file's extension in capitals and a 0, at most 8,
// first; or a FAT date and time, high bytes first), then its index
// in the folder, high byte first, so no two are the same. SORT_ORDER has their indexes sorted by record.
// The host keeps c->sorted (the key it's for, and whether there's a filter) while it runs the module again in
// the same folder; it starts at 0.

// the order's place p (its window)
static unsigned int* Place(unsigned int p) {
  Window(SORT_ORDER + (p >> 8));
  return (unsigned int*)WINDOW + (p & 0xFF);
}
// entry n's record (its window)
static unsigned char* Record(unsigned int n) {
  Window(SORT_BLOCK + (n >> 4));
  return WINDOW + ((n & 15) << 5);
}
// record n into key (load) or key into it
static void Copy(unsigned int n, unsigned char load) {
  unsigned char* r = Record(n);
  unsigned char i = 0;
  do {
    if (load) sort_key[i] = r[i];
    else r[i] = sort_key[i];
  } while (++i != 32);
}
// 1 if record n sorts after key (never the same: the indexes differ)
static unsigned char After(unsigned int n) {
  const unsigned char* r = Record(n);
  unsigned char i = 0;
  while (r[i] == sort_key[i]) ++i;
  return r[i] > sort_key[i];
}

// text in capitals and a 0 at d, at most n characters, returns the end
static unsigned char* Caps(unsigned char* d, const unsigned char* s, unsigned char n) {
  unsigned char ch;
  while (n-- && (ch = *s++)) *d++ = ch >= 'a' && ch <= 'z' ? ch - 32 : ch;
  *d++ = 0;
  return d;
}

// key: entry si's record (its entry read into c->entry)
static unsigned int si, sj, gap, sn, sm; // Sort's (statics: smaller code than locals)
static const unsigned char dates[] = {0, 0, 0, 73, 77, 69}; // each key's FAT date's offset in FileEntry (the time
// after it): cdate, adate, date after the 65-byte name and the size (src/fatfs/file_api.h)
static void Key(void) {
  unsigned char k, dot = 0, *d = sort_key;
  const unsigned char* s = (const unsigned char*)c->entry;
  *d++ = !c->entry->dir;
  if (order == SORT_TYPE) { // a file's extension (after its last dot, not a dotfile's first): none sorts first
    if (!c->entry->dir) for (k = 1; s[k]; ++k) if (s[k] == '.') dot = k;
    d = dot ? Caps(d, s + dot + 1, 8) : (*d = 0, d + 1);
  }
  if (order <= SORT_TYPE) d = Caps(d, s, (unsigned char)(sort_key + 29 - d)); // the name: at most 28 characters
  else {
    s += dates[order];
    *d++ = s[1]; *d++ = s[0];
    if (order != SORT_ACCESSED) { *d++ = s[3]; *d++ = s[2]; } // (an access date has no time)
  }
  *d++ = si >> 8; *d = (unsigned char)si;
}

// a Latin-1 character in capitals
static unsigned char Upper(unsigned char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 0xE0 && ch != 0xF7 && ch != 0xFF) ? ch - 32 : ch;
}
// whether the entry's name (code page 850) has the filter in it, without regard to case
static unsigned char Matches(void) {
  const unsigned char* s = (const unsigned char*)c->entry->name;
  unsigned char j, ch;
  if (!filter_length) return 1;
  for (; *s; ++s) {
    for (j = 0; j < filter_length; ++j) {
      if (!(ch = s[j])) return 0;
      if (ch >= 0x80) ch = cp850[ch - 0x80];
      if (Upper(ch) != Upper(filter[j])) break;
    }
    if (j == filter_length) return 1;
  }
  return 0;
}

// the list: the entries that match the filter, in c->sort's key, their indexes at SORT_ORDER (result set if an
// entry can't be read). A folder of more than SORT_MAX keeps its own order (and lists SORT_MAX matches at most)
static void Sort(void) {
  const unsigned int* g;
  order = c->sort & SORT_KEY;
  if (order > SORT_MODIFIED || total > SORT_MAX) order = 0;
  entries = total;
  if (!(listed = order || filter_length)) return;
  Window(SORT_META); // entries, folders and how many are listed, for the same key and filter
  if ((c->sorted & (SORTED_VALID | SORT_KEY)) == (SORTED_VALID | order) && ((unsigned int*)WINDOW)[0] == total) {
    folders = ((unsigned int*)WINDOW)[1];
    entries = ((unsigned int*)WINDOW)[2];
    return;
  }
  c->sorted &= SORTED_FILTER;
  folders = sn = 0;
  for (si = 0; si < total; ++si) {
    if ((result = ModEntry(si, c->entry))) return;
    if (!Matches()) continue;
    if (sn == SORT_MAX) break;
    folders += c->entry->dir;
    if (order) {
      Key();
      Copy(si, 0);
    }
    *Place(sn++) = si;
  }
  entries = sn;
  if (order) for (g = gaps; (gap = *g); ++g) for (si = gap; si < entries; ++si) { // Shellsort: few moves, no stack
    Copy(sn = *Place(si), 1);
    for (sj = si; sj >= gap && After(sm = *Place(sj - gap)); sj -= gap) *Place(sj) = sm;
    *Place(sj) = sn;
  }
  Window(SORT_META);
  ((unsigned int*)WINDOW)[0] = total;
  ((unsigned int*)WINDOW)[1] = folders;
  ((unsigned int*)WINDOW)[2] = entries;
  c->sorted |= SORTED_VALID | order;
}

// the folder's index of the list's place p (no ..): ▼ reads each kind's order backwards
static unsigned int Entry(unsigned int p) {
  if (!listed) return p;
  if (order && (c->sort & SORT_DESCENDING)) p = p < folders ? folders - 1 - p : entries + folders - 1 - p;
  return *Place(p);
}

// lists the folder (".." below the root, folders, then files), returns the index of the entry named c->find in it,
// else 0 (not moved: c->selected); result is set if it can't be read
static unsigned int ListFolder(unsigned char moved) {
  unsigned char up = c->path[0] != 0, i = 0;
  unsigned int found, p;
  count = 0;
  // a new folder: a cold boot comes back to it (before the list: it writes through FileList's marks); the
  // host wrote the first one, so a run's start doesn't write the card again (about 10 frames)
  if (moved) {
    ModSession(c->path, 0);
    c->sorted = filter_length = 0;
  }
  if ((result = ModList(c->path, c->find[0] ? c->find : 0))) return 0;
  if (c->dir) while ((c->dir[i] = c->path[i])) ++i; // (a new text's folder, as Save As starts in)
  total = c->counts[0];
  found = c->counts[1];
  Sort();
  if (result) return 0;
  count = entries + up;
  if (!c->find[0] || found == 0xFFFF) return moved ? 0 : c->selected; // (a run's start: where it was)
  c->find[0] = 0;
  for (p = 0; p < entries && Entry(p) != found; ++p); // (a folder or, from SEARCH.MOD's results, a file)
  return (listed ? p : found) + up;
}

// the entry at index into the host's entry, returns its kind, or 0xFF and sets result if it can't be read
static unsigned char ListEntry(unsigned int index) {
  if (c->path[0] && !index--) {
    c->entry->name[0] = c->entry->name[1] = '.';
    c->entry->name[2] = 0;
    return KIND_UP;
  }
  if ((result = ModEntry(Entry(index), c->entry))) return 0xFF;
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
  ModText(MOD_HEADER, 1, end);
}
// the header, and the status bar: the hint, or the filter in use
static void Bars(void) {
  Header(0xFF);
  char* p = line;
  unsigned char i;
  if (filter_length) {
    *p++ = ICON_FIND;
    *p++ = ' ';
    for (i = 0; i < filter_length; ++i) *p++ = filter[i];
    *p = 0;
  }
  else ModString(line, S_BROWSER_HINT);
  ModText(MOD_STATUS, 1, line);
}
// the header, an empty status bar and the Loading box, before the folder is read
static void Loading(unsigned char row) {
  Header(row);
  line[0] = 0;
  ModText(MOD_STATUS, 1, line);
  ModString(line, S_LOADING);
  ModBox(line);
}

// a string in the status bar until a key
static void Message(unsigned int id) {
  ModHideBox();
  ModString(line, id);
  ModText(MOD_STATUS, 1, line);
  ModDraw();
  while (!ModWait());
}

// path's folder, /, name: the file a request acts on; 0 if it doesn't fit in size (the folder alone again)
static unsigned char Join(const char* name, unsigned char size) {
  char* dest = c->path + c->length;
  *dest++ = '/';
  while (--size && (*dest++ = *name++));
  if (size) return 1;
  c->path[c->length] = 0;
  return 0;
}

// the filter in use (or none), the list again from the top
static void Filter(void) {
  c->sorted = filter_length ? SORTED_FILTER : 0;
  Sort();
  count = entries + (c->path[0] != 0);
  c->first = 0;
}
// EDIT > FIND, or key typed in the list: SEARCH.MOD's turn, with the whole folder in SORT_ORDER
static unsigned char Find(unsigned char key) {
  filter_length = 0;
  Filter();
  c->view = key;
  c->selected = 0;
  return BROWSE_FIND;
}

// the strings from first as a menu, on line sel; returns the line chosen, PICK_BACK or PICK_CANCEL
static unsigned char Pick(unsigned int first, unsigned char count, unsigned char sel) {
  unsigned char key, i;
  for (i = 0; i < count; ++i) {
    char* d = lines + i * BOX_STRIDE;
    *d = ' ';
    ModString(d + 1, first + i);
  }
  while (1) {
    ModMenu(lines, count, sel);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) sel = sel ? sel - 1 : count - 1;
    else if (key == KEY_DOWN) sel = sel == count - 1 ? 0 : sel + 1;
    else if (key == KEY_ENTER) break;
    else if (key == KEY_ESCAPE || key == KEY_MENU) {
      sel = PICK_CANCEL;
      break;
    }
    else if (key == KEY_BACKSPACE) {
      sel = PICK_BACK;
      break;
    }
  }
  ModHideBox();
  return sel;
}

// Start's menu (c->mode, src/browser/viewer.h), the selection in entry (no name: none): EDIT's CUT and COPY
// here, returns 0, an ACTION_* or a MENU_* for the host, path the file it acts on (src/browser/browser.c)
static unsigned char Menu(void) {
  unsigned char menu = c->menu, item, view = 0, viewer = c->mode >= MENU_VIEWER, count, off, i;
  unsigned int first;
  const char* name;
  c->menu = 0;
  while (1) {
    menu = Pick(viewer ? S_MENU_FILE : S_BMENU_FILE, 5, menu);
    if (menu >= PICK_BACK) return 0;
    if (menu == 4) return viewer ? ACTION_CLOSE : MENU_RESTART;
    if (menu == 3) return MENU_HELP;
    if (menu == 2) return MENU_SETTINGS;
    // FILE: OPEN, OPEN AS, INFO, RENAME, DELETE; a viewer's OPEN AS, INFO (the map's REBUILD first, at
    // OPEN's index, and SAVE, SAVE AS, REVERT after; the tile editor's SAVE last, at RENAME's). EDIT: CUT, COPY, PASTE, FIND; a viewer's COPY
    first = menu ? S_BEDIT_CUT : S_FILE_OPEN;
    count = menu ? 4 : 5;
    off = 0;
    if (viewer) {
      off = 1;
      first = menu ? S_BEDIT_COPY : S_VFILE_OPEN_AS;
      count = menu ? 1 : 2 + (c->mode == MENU_EDITOR); // (the tile editor's SAVE after INFO)
      if (c->mode == MENU_MAP) { // (its EDIT: UNDO, REDO, DELETE, the strings after REVERT: FILE's 6-8)
        off = menu ? 6 : 0;
        first = S_VFILE_REBUILD + off;
        count = 6 - (off >> 1);
      }
    }
    item = 0;
    while (((item = Pick(first, count, item)) < PICK_BACK ? (item += off) : item) == 1 && !menu &&
           (view = Pick(S_VIEW_TEXT, 4, 0)) == PICK_BACK) item -= off; // OPEN AS's B goes back to FILE
    if (item == PICK_BACK) continue;
    if (item == PICK_CANCEL || view == PICK_CANCEL) return 0;
    break;
  }
  if (c->mode == MENU_MAP) {
    if (!item) return ACTION_REBUILD;
    if (item > 3) return item + ACTION_SAVE_AS - 4; // SAVE AS, REVERT; EDIT's UNDO, REDO, DELETE
  }
  if (menu && item == 3) { // FIND: SEARCH.MOD's (ModuleMain)
    search = 1;
    return 0;
  }
  if (menu ? item == 2 : item >= 3) c->sorted &= SORTED_FILTER; // PASTE, RENAME, DELETE: sorted again after
  if (menu && item == 2) { // PASTE: into this folder, the clipboard's name
    if (!c->clipboard[0]) {
      Message(S_CLIPBOARD_EMPTY);
      return 0;
    }
    name = c->clipboard;
    for (i = 0; c->clipboard[i]; ++i) if (c->clipboard[i] == '/') name = c->clipboard + i + 1;
    return Join(name, FS_NAME_SIZE + 1) ? MENU_PASTE : 0;
  }
  if (!c->entry->name[0]) {
    Message(S_SELECT_FILE);
    return 0;
  }
  if (!menu) {
    if (item < 2) return ACTION_OPEN + (item ? view + 1 : VIEW_AUTO);
    if (item == 3) return c->mode >= MENU_MAP ? ACTION_SAVE : ACTION_RENAME;
    if (c->mode == MENU_INFO) return 0; // (its own page)
    if (!Join(c->entry->name, FS_NAME_SIZE + 1)) return 0;
    return item == 2 ? MENU_INFO_PAGE : MENU_DELETE;
  }
  Join(c->entry->name, FS_NAME_SIZE + 1); // CUT, COPY
  for (i = 0; (c->clipboard[i] = c->path[i]); ++i);
  c->cut = !item;
  c->path[c->length] = 0;
  return 0;
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int drawn = LIST_ALL, selected;
  unsigned char key, row, kind, view = VIEW_AUTO, start;
  c = context;
  start = c->start;
  c->length = Length(c->path);
  filter_length = 0;
  if (c->sorted & SORTED_FILTER) { // the filter in use, from the last run
    Window(SORT_META);
    while ((filter[filter_length] = WINDOW[FILTER_TEXT + filter_length])) ++filter_length;
  }
  if (start == BROWSE_START_MENU && c->mode != MENU_BROWSER) { // a viewer's, over it
    c->result = Menu();
    return BROWSE_MENU;
  }
  Loading(0xFF);
  selected = ListFolder(0); // c->find (SEARCH.MOD's result), else back from a request: the same place
  if (start == BROWSE_SEARCH && !result) return Find(c->view);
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
      Join(c->entry->name, FS_NAME_SIZE + 1);
      return BROWSE_RENAME;
    }
    if (start == BROWSE_ACT) {
      key = KEY_ENTER;
      view = c->view;
    }
    else if (start == BROWSE_START_MENU) key = KEY_MENU; // (again on SETTINGS after its B)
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
    else if (key >= ' ' && key < KEY_DELETE) return Find(key); // typed: EDIT > FIND
    else if (key == KEY_BACKSPACE && filter_length) { // B: the whole folder again
      filter_length = 0;
      Filter();
      selected = 0;
      drawn = LIST_ALL;
    }
    else if ((key == KEY_ENTER || key == KEY_RIGHT) && count && kind != KIND_UP) {
      if (ListEntry(selected) == 0xFF) continue; // its full name
      if (kind == KIND_FOLDER) Loading(row);
      if (c->entry->dir) {
        if (Join(c->entry->name, PATH_SIZE - c->length)) {
          c->length = Length(c->path);
          selected = ListFolder(1);
          drawn = LIST_ALL;
        }
        else Message(S_PATH_TOO_LONG);
      }
      else {
        Join(c->entry->name, FS_NAME_SIZE + 1);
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
    else if (key == KEY_INFO) return BROWSE_TERMINAL;
    else if (key == KEY_MENU || key == KEY_F1) {
      c->entry->name[0] = 0;
      if (count && kind != KIND_UP && ListEntry(selected) == 0xFF) continue;
      if (key == KEY_F1) return BROWSE_HELP;
      c->mode = MENU_BROWSER;
      if (!(c->result = Menu())) {
        if (search) return Find(0);
        continue;
      }
      if (c->result >= ACTION_OPEN && c->result < ACTION_CLOSE) { // OPEN, OPEN AS: here
        start = BROWSE_ACT;
        c->view = c->result - ACTION_OPEN;
        continue;
      }
      return BROWSE_MENU;
    }
  }
}
