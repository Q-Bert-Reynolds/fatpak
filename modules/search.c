// SEARCH.MOD: the file browser's EDIT > FIND (BROWSER.MOD asks for it with BROWSE_FIND, src/browser/browser.c runs
// it): the find bar (lib/field.h) under the list, and the on screen keyboard under it without a keyboard (in SGB
// fullscreen the bar is the status bar). As the text is typed the list shows the folder's entries with it in their
// names, without regard to case, in the browser's order (BROWSER.MOD left the whole folder's in SORT_ORDER). Enter
// keeps it as the browser's filter (SORT_META + FILTER_TEXT, SORTED_FILTER: BROWSER.MOD lists it, sorted); Escape,
// Start or the close button drop it. c->view: a character typed in the list to start with, 0 for none.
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

// the bar: in its row (the cursor in it, or the pad on its close button), or in the status bar
static void Draw(void) {
  if (panel & PANEL_ROWS)
    FieldDraw(MOD_FIELD, &field, ICON_FIND, S_FIND_HINT, (on_close ? FIELD_ON_CLOSE : FIELD_ACTIVE) | FIELD_CLOSE);
  else FieldDraw(MOD_STATUS, &field, ICON_FIND, S_FIND_HINT, FIELD_STATUS);
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int event;
  unsigned char key, mods, result, keep = 0, listed = 0, shown;
  c = context;
  total = c->counts[0];
  Window(SORT_META);
  folders = ((unsigned int*)WINDOW)[1];
  key = c->view;
  if (key) {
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
    Draw();
    do event = ModInput(); while (!(key = (unsigned char)event));
    mods = event >> 8;
    if (mods & KB_MOD_CTRL) {
      if ((key | 0x20) == 'z') key = mods & KB_MOD_SHIFT ? KEY_REDO : KEY_UNDO;
      else if ((key | 0x20) == 'y') key = KEY_REDO;
    }
    if (key == KEY_ESCAPE || key == KEY_MENU) break;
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
  c->selected = c->first = 0;
  return 0;
}
