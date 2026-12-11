#ifndef FATPAK_MODULE_EDIT_H
#define FATPAK_MODULE_EDIT_H
// The image editors' file (TILETOOL's, TMAPTOOL's): written back from PSRAM (the menu's FILE > SAVE), and the
// question when the menu's CLOSE, OPEN AS or INFO would leave unsaved edits.
#include "../../build/modules/sdk.h"
#include "../view.h"

#define EDIT_SAVE 0 // EditLeave's choices, its menu's lines
#define EDIT_DISCARD 1
#define EDIT_KEEP 2

// v's file (v->dir, v->name, v->size bytes) from PSRAM block on, in 256-byte pieces (ModStream); SAVED or what
// went wrong in the footer; 0 if it was (v->dirty cleared)
unsigned char EditSave(ViewContext* v, unsigned int block);
unsigned char EditLeave(void); // "Unsaved edits" in the footer, the menu: EDIT_SAVE, EDIT_DISCARD or EDIT_KEEP
#endif
