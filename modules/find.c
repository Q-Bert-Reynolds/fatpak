// FIND.MOD: EDIT > FIND and REPLACE, F3 (src/editor/find.c). The text to find, and its replacement, are typed in
// the status bar (the selection, if short, to start with; else the last ones, kept in PSRAM at FIND_BLOCK) and
// looked for in the text buffer from the cursor on, wrapping at its end, without regard to case (ASCII and
// Latin-1 letters). A match is selected (ModGoto): FIND goes on to the next on Enter or A, REPLACE asks REPLACE,
// SKIP or ALL at each one and types the replacement over it (ModType: an undo step each). Ctrl+D selects the next
// instance of the selection, without asking (none: the word at the cursor is selected first). A large document's
// text is its window's.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"

#define FIND_MAX 40 // characters, in each text
#define FIND_MAGIC 0xF1 // FIND_BLOCK's first byte once it holds the texts (from 1 and 65)
#define NONE 0xFFFF
#define SHOWN 24 // the typed text's last characters the status bar shows

static char find[FIND_MAX + 1], with[FIND_MAX + 1], folded[FIND_MAX];
static unsigned char find_length, with_length;
static char chunk[MODULE_SOURCE_CHUNK], probe[MODULE_SOURCE_CHUNK];
static char line[MAX_ROW_STRIDE + 1];
static unsigned int window; // the PSRAM window as the host had it: the text buffer's blocks are chosen by its low
                            // byte alone (src/editor/text_buffer.asm), so ModType and ModGoto need its high byte back
static char lines[3 * BOX_STRIDE];

static unsigned char Fold(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c;
}
// letters, digits, Latin-1 letters and _ (Ctrl+D's word at the cursor)
static unsigned char IsWord(unsigned char c) {
  return c == '_' || (unsigned char)(c - '0') < 10 || (unsigned char)((c | 0x20) - 'a') < 26 || c >= 0xC0;
}
static unsigned char Length(const char* text) {
  unsigned char n = 0;
  while (text[n]) ++n;
  return n;
}

// the texts as last used (FIND_BLOCK), each only if it's whole: printable, ended within FIND_MAX
static void Load(char* dest, unsigned char from) {
  unsigned char i, c;
  dest[0] = 0;
  if (WINDOW[0] != FIND_MAGIC) return;
  for (i = 0; i <= FIND_MAX; ++i) {
    if (!(c = WINDOW[from + i])) {
      for (c = 0; c <= i; ++c) dest[c] = WINDOW[from + c];
      return;
    }
    if (c < ' ' || (c >= 0x7F && c < 0xA0)) return;
  }
}
static void Store(void) {
  unsigned char i;
  Window(FIND_BLOCK);
  WINDOW[0] = FIND_MAGIC;
  for (i = 0; i <= FIND_MAX; ++i) {
    WINDOW[1 + i] = find[i];
    WINDOW[65 + i] = with[i];
  }
  Window(window);
}

// the status bar: prompt (S_*), then text's last characters and a _ (if text)
static void Status(unsigned int prompt, const char* text) {
  char* p = ModString(line, prompt);
  unsigned char length;
  if (text) {
    length = Length(text);
    *p++ = ' ';
    p = PutText(p, text + (length > SHOWN ? length - SHOWN : 0));
    *p++ = '_';
  }
  *p = 0;
  ModRow(TB_ROWS - 1, line);
}

// a message in the status bar (n in its {}, if not NONE) until a key or about 2 seconds
static void Message(unsigned int id, unsigned int n) {
  unsigned char frames;
  char* p = ModString(line, S_PART(id, 0));
  if (n != NONE) p = ModString(PutNumber(p, n), S_PART(id, 1));
  *p = 0;
  ModRow(TB_ROWS - 1, line);
  for (frames = 0; frames < 120 && !ModKey(); ++frames);
}

// text edited in the status bar after prompt, typed or with the pad's on-screen keyboard (Select shows it): 1 on
// Enter, 0 if cancelled (Escape, Start, or Backspace with nothing typed)
static unsigned char Ask(unsigned int prompt, char* text) {
  unsigned char length = Length(text), key;
  unsigned int event;
  while (1) {
    Status(prompt, text);
    do event = ModInput(); while (!(unsigned char)event);
    key = (unsigned char)event;
    if (event & ((unsigned int)KB_MOD_CTRL << 8)) continue;
    if (key == KEY_ENTER) return 1;
    if (key == KEY_ESCAPE || key == KEY_MENU) return 0;
    if (key == KEY_BACKSPACE) {
      if (!length) return 0;
      text[--length] = 0;
    }
    else if (length < FIND_MAX && key >= ' ' && (key < 0x7F || key >= 0xA0)) {
      text[length++] = key;
      text[length] = 0;
    }
  }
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

// Enter or A: the next match; anything else leaves the one selected
static void FindLoop(unsigned int from) {
  unsigned int pos = SearchAround(from);
  if (pos == NONE) {
    Message(S_NOT_FOUND, NONE);
    return;
  }
  while (1) {
    ModGoto(pos, find_length);
    Status(S_FIND_NEXT, 0);
    while (!(from = ModKey()));
    if (from != KEY_ENTER) return;
    pos = SearchAround(pos + find_length);
  }
}

// REPLACE, SKIP or ALL (the menu, its line chosen; 3 for Escape, Start or B)
static unsigned char Choose(void) {
  unsigned char i, key, sel = 0;
  for (i = 0; i < 3; ++i) {
    lines[i * BOX_STRIDE] = ' ';
    ModString(lines + i * BOX_STRIDE + 1, S_REPLACE_THIS + i);
  }
  while (1) {
    ModMenu(lines, 3, sel);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) sel = sel ? sel - 1 : 2;
    else if (key == KEY_DOWN) sel = sel == 2 ? 0 : sel + 1;
    else if (key == KEY_ENTER) break;
    else if (key == KEY_BACKSPACE || key == KEY_MENU) {
      sel = 3;
      break;
    }
  }
  ModHideBox();
  return sel;
}

// from pos to the end, then from the start up to where it began (moved by the replacements before it)
static void ReplaceLoop(unsigned int pos) {
  unsigned int at, limit = NONE, start = pos, count = 0;
  unsigned char all = 0, choice = 0, wrapped = 0, i;
  while (1) {
    if ((at = Search(pos, limit)) == NONE) {
      if (wrapped) break;
      wrapped = 1;
      pos = 0;
      limit = start;
      continue;
    }
    ModGoto(at, (unsigned int)(all ? FIND_QUIET : FIND_TOP) << 8 | find_length);
    if (!all) {
      choice = Choose();
      if (choice == 3) break;
      all = choice == 2;
    }
    if (choice == 1) { // SKIP
      pos = at + find_length;
      continue;
    }
    if (!with_length) ModType(KEY_DELETE); // (the selection deleted)
    for (i = 0; i < with_length; ++i) ModType(with[i]); // (typed over it)
    ++count;
    pos = at + with_length;
    if (wrapped) limit += with_length - find_length; // (the first pass's, from start on, don't move it)
  }
  if (count) ModGoto(pos, 0);
  if (!count && !wrapped) return;
  Message(count ? S_REPLACED_N : S_NOT_FOUND, count ? count : NONE);
}

// a short selection without control characters becomes the text to find: 1 if it did
static unsigned char Take(unsigned int start, unsigned int end) {
  unsigned char i, n = end - start;
  if (end == start || end - start > FIND_MAX || ModSource(start, chunk) < n) return 0;
  for (i = 0; i < n; ++i) if ((unsigned char)chunk[i] < ' ') return 0;
  for (i = 0; i < n; ++i) find[i] = chunk[i];
  find[i] = 0;
  return 1;
}

// Ctrl+D: the next instance of the selection selected, wrapping (only itself: it stays). No selection: the word at
// the cursor is selected instead, as in other editors. Either becomes the last search (F3)
static void Next(unsigned int start, unsigned int end) {
  unsigned char back, n, i, j, word = start == end;
  if (word) {
    back = start < FIND_MAX ? start : FIND_MAX;
    n = ModSource(start - back, chunk);
    for (i = back; i && IsWord(chunk[i - 1]); --i);
    for (j = back; j < n && j - i < FIND_MAX && IsWord(chunk[j]); ++j);
    if (i == j) return; // (not at a word)
    start -= back - i;
    end = start + (j - i);
  }
  if (!Take(start, end)) return;
  Store();
  find_length = Length(find);
  if (word) {
    ModGoto(start, find_length);
    return;
  }
  for (i = 0; i < find_length; ++i) folded[i] = Fold(find[i]);
  ModGoto(SearchAround(end), find_length);
}

// context: the mode (FIND_SEARCH, FIND_REPLACE, FIND_AGAIN, FIND_NEXT), the cursor, the selection's other end (the cursor if none)
unsigned char ModuleMain(const unsigned int* context) {
  unsigned int cursor = context[1], other = context[2], start, end;
  unsigned char mode = (unsigned char)context[0], i;
  start = cursor < other ? cursor : other;
  end = cursor < other ? other : cursor;
  window = *(volatile unsigned int*)0xBD02;
  Window(FIND_BLOCK);
  Load(find, 1);
  Load(with, 65);
  Window(window);
  if (mode == FIND_NEXT) {
    Next(start, end);
    return 0;
  }
  if (mode == FIND_AGAIN && !find[0]) mode = FIND_SEARCH;
  if (mode != FIND_AGAIN) {
    Take(start, end);
    if (!Ask(S_FIND_PROMPT, find) || !find[0]) return 0;
    if (mode == FIND_REPLACE && !Ask(S_REPLACE_PROMPT, with)) return 0; // (empty: the matches deleted)
    Store();
  }
  find_length = Length(find);
  with_length = Length(with);
  for (i = 0; i < find_length; ++i) folded[i] = Fold(find[i]);
  if (mode == FIND_REPLACE) ReplaceLoop(start);
  else FindLoop(end);
  return 0;
}
