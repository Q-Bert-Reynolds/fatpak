#ifndef FATPAK_EDITOR_ASK_NAME_H
#define FATPAK_EDITOR_ASK_NAME_H

// AskName (src/editor/name.c) and NAME.MOD (modules/name.c): a file name edited in the header after a prompt,
// or on a browser row (RENAME). The host converts the name to Latin-1 and back, and builds the status bar's text.
#include "../constants.h"

typedef struct {
  char name[FS_NAME_SIZE]; // Latin-1, edited in place
  char status[MAX_ROW_STRIDE + 1]; // the status bar under a prompt (its folder), "" for none
  unsigned int prompt; // the header's prompt (a string's id), or NO_PROMPT: on row, in the browser's list
  unsigned char row; // NO_PROMPT's row
  unsigned char bars; // the bars are shown: the prompt in the header, else on the first row
  unsigned char stride; // screen_stride
} NameContext;

#define NO_PROMPT 0xFFFF

#endif
