#ifndef FATPAK_BROWSER_BROWSE_H
#define FATPAK_BROWSER_BROWSE_H

// The file browser: BROWSER.MOD (modules/browser.c) runs the list (folders, the selection, scrolling, keys
// and the mouse); its host, src/browser/browser.c's Browse, carries out what it asks for, whatever runs another
// module or needs page 13 (the module's): opening a file, a game, a viewer, the menu, help, renaming. Then it
// runs the module again, which lists the folder again and comes back to the same place (notes/MULTISELECT.md).
#include "../fatfs/file_api.h"

typedef struct {
  char path[PATH_SIZE + FS_NAME_SIZE]; // the folder ("" the root); a request's file after it, from length
  char find[FS_NAME_SIZE]; // the folder to select once listed (back from it), "" for none
  FileEntry* entry; // the host's: the selection (BrowserMenu's), ModEntry's
  unsigned int* counts; // the host's fs_count, then fs_found (FileList's)
  char* dir; // the host's file_dir without a file open (a new text's folder: each listing's), else 0
  unsigned int selected, first; // the selection's entry and the top row's
  unsigned char rows, stride; // the list's rows (tb_rows) and their characters (screen_stride)
  unsigned char length; // the folder's length in path
  unsigned char start; // BROWSE_LIST, BROWSE_ACT or BROWSE_RENAME: how the module starts
  unsigned char view; // BROWSE_OPEN's VIEW_* (src/browser/viewer.h); BROWSE_ACT's
  unsigned char row; // the selection's row (name_row: the menu's and the rename's)
  unsigned char result; // BROWSE_ERROR's FRESULT
} BrowseContext;

#define BROWSE_LIST   0 // start: list the folder, back on the selection
#define BROWSE_ACT    1 // and open the selection at once with view (a menu's or a viewer's OPEN, OPEN AS)
#define BROWSE_RENAME 2 // and draw it above the on-screen keyboard for AskName, then BROWSE_RENAME

#define BROWSE_CLOSE  0 // the module's requests (its result): back to the text
#define BROWSE_OPEN   1 // path is the selection's file (entry read), view how: a game, a viewer, the text
#define BROWSE_MENU   2 // Start (entry: the selection, or no name)
#define BROWSE_INFO   3 // Select
#define BROWSE_HELP   4 // F1
#define BROWSE_ERROR  5 // the card can't be read: result
// BROWSE_RENAME: path is the selection's file, row its row, entry its name

#endif
