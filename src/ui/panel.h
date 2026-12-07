#ifndef FATPAK_UI_PANEL_H
#define FATPAK_UI_PANEL_H

// The panel under the text: a module's text fields (FIND.MOD's find and replace bars), then the on screen
// keyboard. The fields' rows are tile_buffer rows tb_rows and on (ModText's MOD_FIELD rows), the keyboard's after
// them; their blocks are osk_blocks (the fields' first). In SGB fullscreen the fields have no rows: the module
// edits them in the status bar, and the keyboard floats over the text.
#include "../constants.h"

#define PANEL_MAX (OSK_ROWS + 2) // rows: two fields and the keyboard
#define FIELD_ROWS (panel_state & PANEL_FIELDS)
#define PANEL_INLINE 0x10 // ModPanel: input lives in background rows; reserve only the OSK

extern unsigned char panel_state; // PANEL_* as ModPanel last set them, PANEL_OPEN while the panel is up (src/editor/osk.asm)
extern unsigned char panel_saved; // what opening it changed: 1 the bars were hidden, 2 the OSK was
extern unsigned char field_sel[4]; // each field row's selected columns: first, end (equal: none)
extern unsigned char field_caret[2]; // the cursor sprite in a field: its screen row (0 none), x
extern unsigned char grid_rows, grid_gutter, grid_pin; // ModGrid's (src/wram.asm)
extern void FieldCaret(void); // moves the cursor sprite there, if a field has it (src/editor/editor.asm)

unsigned char PanelRows(void); // rows the panel takes from the text
void PanelBlocks(unsigned char n); // the n rows' blocks (PanelLayout's)
void PanelLayout(void); // after the fields or the keyboard come or go: their blocks, then SetRows
void PanelClose(void); // the screen as it was before the panel opened (bars, keyboard)

// the keyboard has the pad: it moves its highlight and types (else the fields have it)
#define OSK_HAS_PAD() (!(panel_state & PANEL_FIELDS) || (panel_state & PANEL_KEYS))

#endif
