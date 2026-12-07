// SEARCH.MOD: the file browser's EDIT > FIND (BROWSER.MOD asks for it with BROWSE_FIND, src/browser/browser.c runs
// it): the find bar (lib/field.h) under the list, and the on screen keyboard under it without a keyboard (in SGB
// fullscreen the bar is the status bar). As the text is typed the list shows the folder's entries with it in their
// names, without regard to case, in the browser's order (BROWSER.MOD left the whole folder's in SORT_ORDER). Enter
// or the menu's DIRECTORY keep it as the browser's filter (SORT_META + FILTER_TEXT, SORTED_FILTER: BROWSER.MOD
// lists it, sorted); the menu (Escape, Start: DIRECTORY, RECURSIVE, ALL FILES, CANCEL)'s CANCEL or the close button
// drop it. RECURSIVE and ALL FILES look in every folder under this one or the card's root (Walk) and list the
// matches with their paths (Results): A takes the browser to one, B back to the bar. The status bar says Select and
// Start meanwhile; the pad opening it shows the OSK (Select shows or hides it). c->view: a character typed in the
// list to start with, 0 for none.
#include "../build/modules/sdk.h"
#include "../src/browser/browse.h"
#include "lib/field.h"
#include "lib/psram.h"

static BrowseContext* c;
static Field field;
static FieldHistory history;
static unsigned char keys, on_close, panel, rows; // keys: the OSK has the pad; on_close: the pad is on the close button
static unsigned int total, folders; // the folder's entries (no ..) and its folders, which come first
static char line[MAX_ROW_STRIDE + 1];
static char path[PATH_SIZE + FS_NAME_SIZE]; // a walked folder's, and an entry's in it; Choose's lines
static unsigned int head, queued, at, n, sel, top; // Walk's and Results' (statics: smaller code than the stack's)
static unsigned char length, k, from;
static char *s, *slot, *end, *rel;
static unsigned char base; // the walk's start: c->path's characters (0: the root)
static unsigned int found; // the walk's matches
static unsigned char more; // it stopped at a limit (WALK_MAX folders or matches)

#define WALK_QUEUE SORT_BLOCK // RECURSIVE and ALL FILES: the folders to look in, as paths from the start (BROWSER.MOD's
#define WALK_RESULTS (SORT_BLOCK + 56) // records, scratch once SORT_ORDER is sorted), then the matches, 4 slots a block
#define WALK_MAX 224 // of each: 56 blocks
#define SLOT 128
#define PAD_START 0x08 // ModFrame's

// code page 850's $80-$FF in Latin-1 (BROWSER.MOD's, src/browser/charset.c's; ? where it has none)
static const unsigned char cp850[128] = {
  0xC7,0xFC,0xE9,0xE2,0xE4,0xE0,0xE5,0xE7,0xEA,0xEB,0xE8,0xEF,0xEE,0xEC,0xC4,0xC5,
  0xC9,0xE6,0xC6,0xF4,0xF6,0xF2,0xFB,0xF9,0xFF,0xD6,0xDC,0xF8,0xA3,0xD8,0xD7,0x3F,
  0xE1,0xED,0xF3,0xFA,0xF1,0xD1,0xAA,0xBA,0xBF,0xAE,0xAC,0xBD,0xBC,0xA1,0xAB,0xBB,
  0x3F,0x3F,0x3F,0x3F,0x3F,0xC1,0xC2,0xC0,0xA9,0x3F,0x3F,0x3F,0x3F,0xA2,0xA5,0x3F,
  0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0xE3,0xC3,0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0x3F,0xA4,
  0xF0,0xD0,0xCA,0xCB,0xC8,0x3F,0xCD,0xCE,0xCF,0x3F,0x3F,0x3F,0x3F,0xA6,0xCC,0x3F,
  0xD3,0xDF,0xD4,0xD2,0xF5,0xD5,0xB5,0xFE,0xDE,0xDA,0xDB,0xD9,0xFD,0xDD,0xAF,0xB4,
  0xAD,0xB1,0x3F,0xBE,0xB6,0xA7,0xF7,0xB8,0xB0,0xA8,0xB7,0xB9,0xB3,0xB2,0x3F,0xA0};

static unsigned char Latin1(unsigned char ch) {
  return ch >= 0x80 ? cp850[ch - 0x80] : ch;
}
// a Latin-1 character in capitals
static unsigned char Upper(unsigned char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 0xE0 && ch != 0xF7 && ch != 0xFF) ? ch - 32 : ch;
}
// whether the entry's name (code page 850) has the bar's text in it, without regard to case
static unsigned char Matches(void) {
  const unsigned char* s = (const unsigned char*)c->entry->name;
  unsigned char j, ch;
  for (; *s; ++s) {
    for (j = 0; j < field.length; ++j) {
      if (!(ch = s[j])) return 0;
      if (Upper(Latin1(ch)) != Upper(field.text[j])) break;
    }
    if (j == field.length) return 1;
  }
  return !field.length;
}

// the folder's index at the list's place p (no ..), in the browser's order (BROWSER.MOD's Entry)
static unsigned int Entry(unsigned int p) {
  if (!(c->sorted & SORT_KEY)) return p;
  if (c->sort & SORT_DESCENDING) p = p < folders ? folders - 1 - p : total + folders - 1 - p;
  Window(SORT_ORDER + (p >> 8));
  return ((unsigned int*)WINDOW)[p & 0xFF];
}

// the list's rows: .. below the root, then the entries that match until the rows are full
static void List(void) {
  unsigned int p = 0;
  unsigned char row = 0, i, n;
  const unsigned char* s;
  if (c->path[0]) ModText(row++, 1, "..");
  for (; row < rows && p < total; ++p) {
    if (ModEntry(Entry(p), c->entry)) break;
    if (!Matches()) continue;
    s = (const unsigned char*)c->entry->name;
    for (i = 0, n = c->stride - 3; s[i] && i < n; ++i) line[i] = Latin1(s[i]);
    if (c->entry->dir) line[i++] = '/';
    line[i] = 0;
    ModText(row++, 1, line);
  }
  line[0] = 0;
  while (row < rows) ModText(row++, 1, line);
}

// a menu of n strings from first, sel highlighted: the one chosen, 0xFF for B or Start (none)
static unsigned char Choose(unsigned int first, unsigned char n, unsigned char sel) {
  unsigned char i, key;
  for (i = 0; i < n; ++i) {
    path[i * BOX_STRIDE] = ' ';
    ModString(path + i * BOX_STRIDE + 1, first + i);
  }
  while (1) {
    ModMenu(path, n, sel);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) sel = sel ? sel - 1 : n - 1;
    else if (key == KEY_DOWN) sel = sel + 1 < n ? sel + 1 : 0;
    else if (key == KEY_ENTER) break;
    else if (key == KEY_BACKSPACE || key == KEY_MENU) {
      sel = 0xFF;
      break;
    }
  }
  ModHideBox();
  return sel;
}

// n (WALK_MAX at most) in decimal at p, returns its end
static char* Number(char* p, unsigned char n) {
  static const unsigned char tens[] = {100, 10, 1};
  unsigned char i, d, any = 0;
  for (i = 0; i < 3; ++i) {
    for (d = '0'; n >= tens[i]; ++d) n -= tens[i];
    if (d != '0' || any || i == 2) {
      *p++ = d;
      any = 1;
    }
  }
  return p;
}

// src copied to dest, returns the copy's end (its 0)
static char* Copy(char* dest, const char* src) {
  while ((*dest = *src++)) ++dest;
  return dest;
}

// slot i of the walk's folders or matches (block)
static char* Slot(unsigned int block, unsigned int i) {
  Window(block + (i >> 2));
  return (char*)WINDOW + ((i & 3) << 7);
}

// RECURSIVE (all: ALL FILES): the folders under c->path (all: the root) looked in, breadth first, those with the bar's
// text in their names kept at WALK_RESULTS as paths from there (a folder's with a / after it). A box counts them;
// Start or Escape stops it (0). c->path is the walk's (host memory, as ModList needs), first kept in path: Restore
static unsigned char Walk(unsigned char all) {
  queued = 1;
  base = all ? 0 : c->length;
  from = base + 1; // the paths from the start begin there (c->path's are /a/b, the root's "")
  rel = c->path + from;
  found = more = 0;
  Copy(path, c->path); // (kept: ModList and ModEntry read host memory, so c->path is the walk's)
  *Slot(WALK_QUEUE, 0) = 0;
  for (head = 0; head < queued; ++head) {
    *Number(ModString(line, S_PART(S_SEARCHING, 0)), (unsigned char)found) = 0;
    ModBox(line);
    if ((ModFrame() & PAD_START) || (unsigned char)ModEvent() == KEY_ESCAPE) return 0;
    end = c->path + base; // (c->path's first base characters are the start's)
    s = Slot(WALK_QUEUE, head);
    *end = 0;
    if (*s) {
      *end++ = '/';
      end = Copy(end, s);
    }
    if (ModList(c->path, 0)) continue;
    n = c->counts[0];
    for (at = 0; at < n; ++at) {
      if (ModEntry(at, c->entry)) break;
      *end = '/';
      k = (unsigned char)(Copy(end + 1, c->entry->name) - c->path);
      if (c->entry->dir) {
        if (k >= PATH_SIZE || queued == WALK_MAX) more = 1; // (too deep: the browser's paths can't hold it)
        else Copy(Slot(WALK_QUEUE, queued++), rel);
      }
      if (Matches()) {
        if (found == WALK_MAX || k - from >= SLOT - 1) more = 1;
        else {
          slot = Copy(Slot(WALK_RESULTS, found++), rel);
          if (c->entry->dir) *slot++ = '/';
          *slot = 0;
        }
      }
    }
  }
  return 1;
}


// the matches' list (their paths from the walk's start), the status bar's count: Up, Down, Page Up and Down; A
// (Enter) takes the browser to the one selected (its folder listed, it selected: 1), B or Start back to the bar
static unsigned char Results(void) {
  unsigned char row, key;
  char* p;
  sel = top = 0;
  ModPanel(0);
  ModHideBox();
  p = Number(ModString(line, S_PART(S_SEARCH_FOUND, 0)), (unsigned char)found);
  if (more) *p++ = '+';
  ModString(p, S_PART(S_SEARCH_FOUND, 1));
  ModText(MOD_STATUS, 1, line);
  while (1) {
    if (sel < top) top = sel;
    else if (sel >= top + c->rows) top = sel - c->rows + 1;
    for (row = 0; row < c->rows; ++row) {
      k = 0;
      if ((at = top + row) < found)
        for (s = Slot(WALK_RESULTS, at), length = c->stride - 3; s[k] && k < length; ++k) line[k] = Latin1((unsigned char)s[k]);
      line[k] = 0;
      ModText(row, 1, line);
    }
    ModSelect(found ? sel - top : 0xFF, 0, 0xFF);
    do key = ModKey(); while (!key);
    if (key == KEY_BACKSPACE || key == KEY_MENU) return 0;
    if (!found) continue;
    if (key == KEY_UP && sel) --sel;
    else if (key == KEY_DOWN && sel + 1 < found) ++sel;
    else if (key == KEY_PAGE_UP) sel = sel > c->rows ? sel - c->rows : 0;
    else if (key == KEY_PAGE_DOWN) sel = sel + c->rows < found ? sel + c->rows : found - 1;
    else if (key == KEY_ENTER || key == KEY_RIGHT) break;
  }
  // the browser in its folder (c->path, from the start), its name to select (c->find), the list sorted again
  end = Copy(path, Slot(WALK_RESULTS, sel));
  if (end[-1] == '/') *--end = 0; // (a folder's)
  while (end != path && end[-1] != '/') --end; // its name
  Copy(c->find, end);
  slot = c->path + base;
  if (end != path) { // in a folder under the start
    end[-1] = 0;
    *slot++ = '/';
    slot = Copy(slot, path);
  }
  *slot = 0;
  c->length = (unsigned char)(slot - c->path);
  c->sorted = 0;
  return 1;
}

// the bar: in its row (the cursor in it, or the pad on its close button), or in the status bar
static void Draw(void) {
  if (panel & PANEL_ROWS)
    FieldDraw(MOD_FIELD, &field, ICON_FIND, S_FIND_HINT, (on_close ? FIELD_ON_CLOSE : FIELD_ACTIVE) | FIELD_CLOSE);
  else FieldDraw(MOD_STATUS, &field, ICON_FIND, S_FIND_HINT, FIELD_STATUS);
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int event;
  unsigned char key, mods, result, keep = 0, listed = 0, shown, hint = 1; // hint: PANEL_INPUT_KEYS or 0 as shown, 1 to draw
  c = context;
  total = c->counts[0];
  Window(SORT_META);
  folders = ((unsigned int*)WINDOW)[1];
  key = c->view;
  if (key == SEARCH_SEEDED) {
    FieldSet(&field, (const char*)WINDOW + FILTER_TEXT, FILTER_MAX);
    field.length = field.caret = field.anchor = 0;
    while (field.text[field.length]) ++field.length;
    field.caret = field.anchor = field.length;
  }
  else if (key) {
    FieldSet(&field, (const char*)&key, 1);
    field.anchor = 1; // (typed: the cursor after it, nothing selected)
  }
  FieldStart(&history, &field, 1, 0);
  keys = 1; // the keyboard has the pad, if it's shown
  ModSelect(0xFF, 0, 0xFF);
  while (1) {
    panel = ModPanel(1 | (keys ? PANEL_KEYS : 0));
    if (!(panel & PANEL_OSK)) keys = 0;
    shown = c->rows - (panel & PANEL_ROWS ? (panel & PANEL_OSK ? 1 + OSK_ROWS : 1) : 0);
    if (!listed || shown != rows) { // the text changed, or the list's rows (the OSK came or went)
      rows = shown;
      List();
      listed = 1;
    }
    if ((panel & PANEL_ROWS) && hint != (panel & PANEL_INPUT_KEYS)) { // the pad's or the keyboard's
      hint = panel & PANEL_INPUT_KEYS; // (in SGB fullscreen the bar is the status bar)
      ModString(line, hint ? S_FIND_KEYS_FOOTER : S_FIND_FOOTER);
      ModText(MOD_STATUS, 1, line);
    }
    Draw();
    do event = ModInput(); while (!(key = (unsigned char)event));
    mods = event >> 8;
    if (mods & KB_MOD_CTRL) {
      if ((key | 0x20) == 'z') key = mods & KB_MOD_SHIFT ? KEY_REDO : KEY_UNDO;
      else if ((key | 0x20) == 'y') key = KEY_REDO;
    }
    if (key == KEY_CLOSE || key == KEY_ESCAPE) break; // a click on the close button, or Escape: CANCEL
    if (key == KEY_MENU) { // (Start, Menu, Super) DIRECTORY, RECURSIVE, ALL FILES or CANCEL
      if ((result = Choose(S_SEARCH_DIRECTORY, 4, 0)) == 0xFF) continue;
      if (result == 1 || result == 2) { // RECURSIVE, ALL FILES: the matches' list, then the bar again unless one's chosen
        result = Walk(result == 2) && Results();
        ModHideBox();
        if (result) break;
        Copy(c->path, path); // (as it was before Walk)
        ModList(c->path, 0); // (the bar's folder listed again)
        listed = 0;
        hint = 1;
        continue;
      }
      keep = !result;
      break;
    }
    if (key == KEY_LAYOUT) { // Select showed or hid the OSK (it has the pad if it's shown)
      keys = 1;
      continue;
    }
    if (on_close) { // A (Enter) presses the close button, left or up goes back to the bar
      if (key == KEY_ENTER) break;
      if (key == KEY_RIGHT) continue;
      on_close = 0;
      if (key == KEY_LEFT || key == KEY_UP) continue;
    }
    if (key == KEY_UNDO || key == KEY_REDO) {
      if (FieldUndo(&history, &field, 1, key == KEY_REDO) != 0xFF) listed = 0;
    }
    else if (key == KEY_ENTER) {
      keep = 1;
      break;
    }
    else if (key == KEY_UP) keys = 0; // off the keyboard, to the bar
    else if (key == KEY_DOWN) keys = (panel & PANEL_OSK) != 0;
    else if (key == KEY_RIGHT && mods == KB_MOD_PAD && !keys && (panel & PANEL_ROWS) &&
             field.caret == field.length && field.anchor == field.caret)
      on_close = 1; // the pad right from the bar's end: to its close button
    else if ((result = FieldKey(&field, key, mods)) == FIELD_EDITED) {
      FieldPush(&history, &field, 1, 0);
      listed = 0;
    }
  }
  ModPanel(0);
  if (keep && field.length) { // the browser's filter: it lists the folder again, filtered and sorted
    Window(SORT_META);
    for (key = 0; key <= field.length; ++key) WINDOW[FILTER_TEXT + key] = field.text[key];
    c->sorted = SORTED_FILTER;
  }
  c->selected = c->first = 0; // (a match chosen: c->find)
  return 0;
}
