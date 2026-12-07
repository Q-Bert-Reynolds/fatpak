#ifndef FATPAK_BROWSER_BROWSE_H
#define FATPAK_BROWSER_BROWSE_H

// The file browser: BROWSER.MOD (modules/browser.c) runs the list (folders, the selection, scrolling, keys
// and the mouse); its host, src/browser/browser.c's Browse, carries out what it asks for, whatever runs another
// module or needs page 13 (the module's): opening a file, a game, a viewer, help, renaming, and what Start's
// menu chose that needs the host (pasting, deleting, settings), and SEARCH.MOD's find bar (EDIT > FIND). Then it
// runs the module again, which lists the folder again and comes back to the same place (notes/MULTISELECT.md).
// A viewer's Start runs the module for its menu alone (BROWSE_START_MENU), over the view.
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
  unsigned char result; // BROWSE_ERROR's FRESULT; BROWSE_MENU's choice (0, ACTION_*, MENU_*: src/browser/viewer.h)
  char* clipboard; // the host's file clipboard (EDIT's CUT and COPY): a path, "" none
  unsigned char cut; // the clipboard is a CUT's: PASTE moves it
  unsigned char mode; // the menu's MENU_* (src/browser/viewer.h)
  unsigned char menu; // the line of Start's box it opens on (SETTINGS after its B)
  unsigned char sort; // SETTINGS > SORT's sort_mode (src/constants.h's SORT_*)
  unsigned char sorted; // the SORT_* key the module's order at SORT_ORDER is for, SORTED_*: kept between its runs
  unsigned char terminal; // bit 0: session initialized (PSRAM); bit 1: resume after a command; bit 2: host directory-write support; kept until Browse returns
} BrowseContext;

// BrowseContext.sorted: 0 at first (no filter, nothing sorted), and after PASTE, RENAME, DELETE (the filter kept)
#define SORTED_FILTER 0x40 // the list is filtered (EDIT > FIND: SEARCH.MOD), its text at SORT_META + FILTER_TEXT
#define SORTED_VALID  0x80 // SORT_ORDER's list is whole, for the low bits' SORT_* key (and the filter, if there's one)
#define FILTER_TEXT   8 // SORT_META's: entries, folders and listed (2 bytes each), then the filter's text and a 0
#define FILTER_MAX    40 // its characters (FIELD_MAX)

#define BROWSE_LIST   0 // start: list the folder, back on the selection
#define BROWSE_ACT    1 // and open the selection at once with view (a menu's or a viewer's OPEN, OPEN AS)
#define BROWSE_RENAME 2 // and draw it above the on-screen keyboard for AskName, then BROWSE_RENAME
#define BROWSE_START_MENU 3 // Start's menu (mode): MENU_BROWSER's after the list, a viewer's alone (no list)

#define BROWSE_SEARCH 4 // start: prepare the list, then open SEARCH.MOD (view: seed flag)
#define BROWSE_EDITOR 7 // terminal: return to the existing editor
#define BROWSE_GREP 8 // terminal: return to the editor and open its seeded Find panel
#define BROWSE_INFO 9 // terminal: full file info (host adapter)
#define SEARCH_SEEDED 0xFF // view: search text at SORT_META + FILTER_TEXT

#define BROWSE_CLOSE  0 // the module's requests (its result): back to the text
#define BROWSE_OPEN   1 // path is the selection's file (entry read), view how: a game, a viewer, the text
#define BROWSE_MENU   2 // Start's menu chose result (path: the file it acts on, after length)
#define BROWSE_TERMINAL 3 // Select/Tab: switch to the terminal (folder path unchanged)
#define BROWSE_HELP   4 // F1
#define BROWSE_ERROR  5 // the card can't be read: result
#define BROWSE_FIND   6 // EDIT > FIND or a character typed (view: it, else 0): SEARCH.MOD, the list unfiltered in
                        // SORT_ORDER (sorted: SORTED_VALID) for it
// BROWSE_RENAME: path is the selection's file, row its row, entry its name

#endif
