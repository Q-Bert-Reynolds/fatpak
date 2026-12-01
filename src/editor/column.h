#ifndef FATPAK_EDITOR_COLUMN_H
#define FATPAK_EDITOR_COLUMN_H

#include "../constants.h"

// column selection (column.asm): Alt+Shift+arrows, Alt and a drag
extern unsigned char column; // 0, COLUMN_KEYS or COLUMN_MOUSE (constants.h)
extern unsigned char col_a, col_c; // the anchor's and cursor's columns
unsigned char InColumn(void); // whether the selection is a column
void ColumnMove(unsigned char key); // Alt+Shift+arrows
void ColumnHighlight(void); // render_sel from the block
unsigned char ColumnCopy(void); // 0 if it doesn't fit
void ColumnEdit(unsigned char key); // a key typed, KEY_BACKSPACE, KEY_DELETE, or 0: paste

#endif
