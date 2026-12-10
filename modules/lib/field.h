#ifndef FATPAK_MODULE_FIELD_H
#define FATPAK_MODULE_FIELD_H
// Text fields for modules: a line of Latin-1 text with a cursor and a selection, edited with keys (FieldKey),
// drawn in one of the panel's rows over the on screen keyboard (ModText's MOD_FIELD rows, ModField) or, where the
// panel has no rows (SGB fullscreen), in the status bar. Undo and redo keep the fields' states in PSRAM
// (NAME_HISTORY_BLOCK's 16 blocks: NAME.MOD's, never running at the same time). FIND.MOD's find and replace bars.
#ifndef FIELD_MAX // the terminal's modules make it TERMINAL_LINE
#define FIELD_MAX 40 // characters
#endif

typedef struct {
  char text[FIELD_MAX + 1];
  unsigned char length;
  unsigned char caret; // the cursor, before text[caret]
  unsigned char anchor; // the selection's other end (caret: none)
  unsigned char left; // the first character shown (scrolled to the cursor)
} Field;

typedef struct {
  unsigned char current, first, last; // FieldPush's slots, in a ring of 64
} FieldHistory;

// FieldKey's results
#define FIELD_MOVED 1
#define FIELD_EDITED 2

// FieldDraw's flags
#define FIELD_ACTIVE 1 // the cursor is in it
#define FIELD_CLOSE 2 // the close button at its right edge
#define FIELD_STATUS 4 // in the status bar: the cursor a _, no selection shown
#define FIELD_ON_CLOSE 8 // the close button highlighted (not FIELD_ACTIVE: the pad is on it)

void FieldSet(Field* f, const char* text, unsigned char length); // the text, all of it selected
unsigned char FieldKey(Field* f, unsigned char key, unsigned char mods); // 0 if it isn't the field's key
void FieldDraw(unsigned char row, Field* f, unsigned char icon, unsigned int hint, unsigned char flags);
void FieldStart(FieldHistory* h, Field* fields, unsigned char count, unsigned char active); // the first state
void FieldPush(FieldHistory* h, Field* fields, unsigned char count, unsigned char active); // after an edit
// KEY_UNDO or KEY_REDO (redo): the fields as they were; returns the field the cursor was in, 0xFF if there's none
unsigned char FieldUndo(FieldHistory* h, Field* fields, unsigned char count, unsigned char redo);

#endif
