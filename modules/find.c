// FIND.MOD: EDIT > FIND, REPLACE and REPLACE ALL, F3, Ctrl+D (src/editor/find.c). FIND and REPLACE open the panel's
// text fields (lib/field.h) between the text and the on screen keyboard: the find bar, with the selection (if short)
// to start with, and in REPLACE the replace bar under it; the bars come back if full screen hid them, and the OSK if
// there's no keyboard or the pad opened them (Select shows or hides it). The D-pad or the arrows move between the
// keyboard and the bars, Tab between the bars; in a bar they move the cursor and select (A held is Shift). The text
// is looked for in the text buffer from the cursor on, wrapping at its end, without regard to case (ASCII and Latin-1
// letters). Enter selects the next match (FIND, "X of Y matches"); in REPLACE it types the replacement over it
// (ModType: an undo step each) and leaves the cursor after it; in REPLACE ALL (its empty bar says so) it replaces
// them all after asking. With the pad B deletes and a tap of A is Enter; right from the find bar's end goes to its
// close button. The status bar says Select and Start until the first result. Escape, Start or the OSK's menu key:
// FIND, REPLACE, REPLACE ALL (each done at once if its bars are up, else they come), CANCEL. CANCEL and the close
// button (A on it, a click) close the panel: the screen as it was, the last match selected. F3 finds the last search
// again without the panel, Ctrl+D selects the next instance of the selection (none: the word at the cursor is
// selected first). The last texts are kept in PSRAM at FIND_BLOCK. A large document's text is its window's.
#include "../build/modules/sdk.h"
#include "../src/editor/find.h"
#include "lib/field.h"
#include "lib/psram.h"
#include "lib/text.h"

#define FIND_MAGIC 0xF1 // FIND_BLOCK's first byte once it holds the texts (from 1 and 65)
#define NONE 0xFFFF

static Field fields[2]; // the find bar's, the replace bar's
static FieldHistory history;
static char folded[FIELD_MAX];
static unsigned char find_length, count, active, keys, panel, on_close, all; // on_close: the pad on the close button,
                                                                             // all: REPLACE ALL
static char chunk[MODULE_SOURCE_CHUNK], probe[MODULE_SOURCE_CHUNK];
static char line[MAX_ROW_STRIDE + 1];
static unsigned int window; // the PSRAM window as the host had it: the text buffer's blocks are chosen by its low
                            // byte alone (src/editor/text_buffer.asm), so ModType and ModGoto need its high byte back
static unsigned int sel_pos, sel_length; // the editor's selection, as the context or ModGoto last gave it
static unsigned int replaced;
static char lines[4 * BOX_STRIDE];

static unsigned char Fold(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c;
}
// letters, digits, Latin-1 letters and _ (Ctrl+D's word at the cursor)
static unsigned char IsWord(unsigned char c) {
  return c == '_' || (unsigned char)(c - '0') < 10 || (unsigned char)((c | 0x20) - 'a') < 26 || c >= 0xC0;
}

// the last search (FIND_BLOCK), if it's whole: printable, ended within FIELD_MAX
static void Load(void) {
  unsigned char i, c;
  Window(FIND_BLOCK);
  if (WINDOW[0] == FIND_MAGIC) for (i = 0; i <= FIELD_MAX; ++i) {
    if (!(c = WINDOW[1 + i])) {
      FieldSet(&fields[0], (const char*)WINDOW + 1, i);
      break;
    }
    if (c < ' ' || (c >= 0x7F && c < 0xA0)) break;
  }
  Window(window);
}
static void Store(void) {
  unsigned char i;
  Window(FIND_BLOCK);
  WINDOW[0] = FIND_MAGIC;
  for (i = 0; i <= FIELD_MAX; ++i) {
    WINDOW[1 + i] = fields[0].text[i];
    WINDOW[65 + i] = fields[1].text[i];
  }
  Window(window);
}

// the status bar: string id, with numbers in its first {} (a) and second (b), as many as it has (n)
static void Status(unsigned int id, unsigned char n, unsigned int a, unsigned int b) {
  char* p = ModString(line, S_PART(id, 0));
  if (n) p = ModString(PutNumber(p, a), S_PART(id, 1));
  if (n > 1) p = ModString(PutNumber(p, b), S_PART(id, 2));
  ModText(MOD_STATUS, 1, line);
}

// whether the text at pos is the one to find
static unsigned char Matches(unsigned int pos) {
  unsigned char i;
  if (ModSource(pos, probe) < find_length) return 0;
  for (i = 0; i < find_length; ++i) if (Fold(probe[i]) != folded[i]) return 0;
  return 1;
}

// the first match starting from pos up to limit (exclusive; NONE: the text's end), else NONE
static unsigned int Search(unsigned int pos, unsigned int limit) {
  unsigned char n, i, first = folded[0];
  while (pos < limit && (n = ModSource(pos, chunk))) {
    for (i = 0; i < n && pos + i < limit; ++i)
      if (Fold(chunk[i]) == first && Matches(pos + i)) return pos + i;
    pos += n;
  }
  return NONE;
}
// from pos to the end, then from the start up to pos
static unsigned int SearchAround(unsigned int pos) {
  unsigned int at = Search(pos, NONE);
  return at != NONE ? at : Search(0, pos);
}

// how many matches the text has; *index: the one at pos's number (from 1; 0 if none starts there)
static unsigned int Count(unsigned int pos, unsigned int* index) {
  unsigned int at = 0, n = 0;
  *index = 0;
  while ((at = Search(at, NONE)) != NONE) {
    if (at == pos) *index = n + 1;
    ++n;
    at += find_length;
  }
  return n;
}

static void Go(unsigned int pos, unsigned int length) {
  ModGoto(pos, length);
  sel_pos = pos;
  sel_length = length;
}

// the find bar's text, ready to search for (kept for F3); 0 if there's none
static unsigned char Prepare(void) {
  unsigned char i;
  find_length = fields[0].length;
  for (i = 0; i < find_length; ++i) folded[i] = Fold(fields[0].text[i]);
  Store();
  return find_length;
}

// Enter (FIND) and F3: the next match after the selection, selected
static void FindNext(void) {
  unsigned int at, n, index;
  if (!Prepare()) return;
  if ((at = SearchAround(sel_pos + sel_length)) == NONE) {
    Status(S_NOT_FOUND, 0, 0, 0);
    return;
  }
  Go(at, find_length);
  n = Count(at, &index);
  Status(S_MATCHES, 2, index, n);
}

// the replacement typed over the selection (ModType: deleting it if it's empty)
static void Type(void) {
  unsigned char i;
  if (!fields[1].length) ModType(KEY_DELETE);
  for (i = 0; i < fields[1].length; ++i) ModType(fields[1].text[i]);
}

// Enter (REPLACE): the selected match, else the next one, replaced, the cursor after it
static void ReplaceNext(void) {
  unsigned int at, n, index;
  if (!Prepare()) return;
  at = sel_length == find_length && Matches(sel_pos) ? sel_pos : SearchAround(sel_pos + sel_length);
  if (at == NONE) {
    Status(S_NOT_FOUND, 0, 0, 0);
    return;
  }
  ModGoto(at, (unsigned int)FIND_QUIET << 8 | find_length);
  Type();
  Go(at + fields[1].length, 0);
  n = Count(NONE, &index);
  Status(S_REPLACED_LEFT, 2, ++replaced, n);
}

// a menu of n strings from first, sel highlighted: the one chosen, 0xFF for B or Start (none)
static unsigned char Choose(unsigned int first, unsigned char n, unsigned char sel) {
  unsigned char i, key;
  for (i = 0; i < n; ++i) {
    lines[i * BOX_STRIDE] = ' ';
    ModString(lines + i * BOX_STRIDE + 1, first + i);
  }
  while (1) {
    ModMenu(lines, n, sel);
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

// REPLACE ALL: every match replaced, from the start, the cursor after the last (ask: Enter's, REPLACE ALL or CANCEL
// first; the menu's REPLACE ALL was asked already)
static void ReplaceAll(unsigned char ask) {
  unsigned int at, pos = 0, n = 0;
  if (!Prepare() || (ask && Choose(S_REPLACE_ALL, 2, 0))) return;
  while ((at = Search(pos, NONE)) != NONE) {
    ModGoto(at, (unsigned int)FIND_QUIET << 8 | find_length);
    Type();
    ++n;
    pos = at + fields[1].length;
  }
  if (!n) {
    Status(S_NOT_FOUND, 0, 0, 0);
    return;
  }
  Go(pos, 0);
  replaced += n;
  Status(S_REPLACED_N, 1, n, 0);
}

// a short selection without control characters into the find bar (all of it selected): 1 if it went
static unsigned char Take(unsigned int start, unsigned int end) {
  unsigned char i, n = end - start;
  if (end == start || end - start > FIELD_MAX || ModSource(start, chunk) < n) return 0;
  for (i = 0; i < n; ++i) if ((unsigned char)chunk[i] < ' ') return 0;
  FieldSet(&fields[0], chunk, n);
  return 1;
}

// Ctrl+D: the next instance of the selection selected, wrapping (only itself: it stays). No selection: the word at
// the cursor is selected instead, as in other editors. Either becomes the last search (F3)
static void Next(unsigned int start, unsigned int end) {
  unsigned char back, n, i, j, word = start == end;
  if (word) {
    back = start < FIELD_MAX ? start : FIELD_MAX;
    n = ModSource(start - back, chunk);
    for (i = back; i && IsWord(chunk[i - 1]); --i);
    for (j = back; j < n && j - i < FIELD_MAX && IsWord(chunk[j]); ++j);
    if (i == j) return; // (not at a word)
    start -= back - i;
    end = start + (j - i);
  }
  if (!Take(start, end) || !Prepare()) return;
  ModGoto(word ? start : SearchAround(end), find_length);
}

// the bars: in their rows (the cursor in the active one), or the active one in the status bar
static void Draw(void) {
  if (!(panel & PANEL_ROWS)) {
    FieldDraw(MOD_STATUS, &fields[active], active ? ICON_REPLACE : ICON_FIND,
              active ? (all ? S_REPLACE_ALL_HINT : S_REPLACE_HINT) : S_FIND_HINT, FIELD_STATUS);
    return;
  }
  FieldDraw(MOD_FIELD, &fields[0], ICON_FIND, S_FIND_HINT,
            (on_close ? FIELD_ON_CLOSE : active ? 0 : FIELD_ACTIVE) | FIELD_CLOSE);
  if (count == 2)
    FieldDraw((unsigned char)(MOD_FIELD + 1), &fields[1], ICON_REPLACE, all ? S_REPLACE_ALL_HINT : S_REPLACE_HINT,
              active ? FIELD_ACTIVE : 0);
}

// FIND and REPLACE: the bars until they're closed. (The history keeps both bars, whichever are up)
static void Bars(void) {
  unsigned int event;
  unsigned char key, mods, result, redraw = 1, hint = 1; // hint: PANEL_INPUT_KEYS or 0 as shown, 1 to draw, 2 a message
  FieldStart(&history, fields, 2, 0);
  keys = 1; // the keyboard has the pad, if it's shown
  on_close = 0;
  while (1) {
    panel = ModPanel(count | (keys ? PANEL_KEYS : 0));
    if (!(panel & PANEL_OSK)) keys = 0;
    if (hint != 2 && (panel & PANEL_ROWS) && hint != (panel & PANEL_INPUT_KEYS)) { // the pad's or the keyboard's
      hint = panel & PANEL_INPUT_KEYS; // (in SGB fullscreen the bar is the status bar)
      Status(hint ? S_FIND_KEYS_FOOTER : S_FIND_FOOTER, 0, 0, 0);
    }
    if (redraw) Draw();
    redraw = 0;
    event = ModInput();
    if (!(key = (unsigned char)event)) continue;
    mods = event >> 8;
    redraw = 1;
    if (mods & KB_MOD_CTRL) {
      if ((key | 0x20) == 'z') key = mods & KB_MOD_SHIFT ? KEY_REDO : KEY_UNDO;
      else if ((key | 0x20) == 'y') key = KEY_REDO;
    }
    if (key == KEY_CLOSE || key == KEY_ESCAPE) break; // a click on the close button, or Escape: CANCEL
    if (key == KEY_MENU) { // (Start, Menu, Super) FIND, REPLACE, REPLACE ALL or CANCEL
      if ((result = Choose(S_FMENU_FIND, 4, all ? 2 : count - 1)) == 3) break;
      if (!result) { // FIND: the replace bar goes
        count = 1;
        all = active = 0;
        hint = 2;
        FindNext();
      }
      else if (result != 0xFF) { // REPLACE or REPLACE ALL: done if the replace bar is up, else it comes
        all = result == 2;
        if (count == 1) count = active = 1;
        else {
          hint = 2;
          if (all) ReplaceAll(0);
          else ReplaceNext();
        }
      }
      continue;
    }
    if (key == KEY_LAYOUT) { // Select showed or hid the OSK (it has the pad if it's shown)
      keys = 1;
      continue;
    }
    if (on_close) { // A (Enter) presses the close button, left or up goes back to the find bar
      if (key == KEY_ENTER) break;
      if (key == KEY_RIGHT) continue;
      on_close = 0;
      if (key == KEY_LEFT || key == KEY_UP) continue;
    }
    if (key == KEY_UNDO || key == KEY_REDO) {
      if ((result = FieldUndo(&history, fields, 2, key == KEY_REDO)) != 0xFF) active = result;
    }
    else if (key == KEY_TAB) active = count - 1 - active;
    else if (key == KEY_UP) { // off the keyboard to the bar above it, or to the find bar
      if (keys) active = count - 1;
      else active = 0;
      keys = 0;
    }
    else if (key == KEY_DOWN) { // to the replace bar, or the keyboard
      if (active + 1 < count) active = 1;
      else if (panel & PANEL_OSK) keys = 1;
    }
    else if (key == KEY_ENTER) { // (the bars stay as they are: in the status bar, its message stays)
      hint = 2;
      if (count == 1) FindNext();
      else if (all) ReplaceAll(1);
      else ReplaceNext();
      redraw = 0;
    }
    else if (key == KEY_RIGHT && mods == KB_MOD_PAD && !active && !keys && (panel & PANEL_ROWS) &&
             fields[0].caret == fields[0].length && fields[0].anchor == fields[0].caret)
      on_close = 1; // the pad right from the find bar's end: to its close button
    else if ((result = FieldKey(&fields[active], key, mods)) == FIELD_EDITED) FieldPush(&history, fields, 2, active);
    else if (!result) redraw = 0;
  }
  ModPanel(0);
  Store();
}

// context: the mode (FIND_SEARCH, FIND_REPLACE, FIND_AGAIN, FIND_NEXT, FIND_REPLACE_ALL), the cursor, the selection's other end (the
// cursor if none)
unsigned char ModuleMain(const unsigned int* context) {
  unsigned int cursor = context[1], other = context[2], start, end;
  unsigned char mode = (unsigned char)context[0];
  start = cursor < other ? cursor : other;
  end = cursor < other ? other : cursor;
  sel_pos = start;
  sel_length = end - start;
  window = *(volatile unsigned int*)0xBD02;
  if (mode == FIND_NEXT) {
    Next(start, end);
    return 0;
  }
  if (mode == FIND_AGAIN) {
    Load();
    if (fields[0].length) {
      FindNext();
      for (mode = 0; mode < 120 && !ModKey(); ++mode); // its message until a key or about 2 seconds: the editor
      return 0;                                         // draws the status bar again after
    }
    mode = FIND_SEARCH;
  }
  if (mode == FIND_SEEDED) { Load(); mode = FIND_SEARCH; }
  else Take(start, end);
  all = mode == FIND_REPLACE_ALL;
  count = mode == FIND_SEARCH ? 1 : 2;
  Bars();
  return 0;
}
