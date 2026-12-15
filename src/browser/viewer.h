#ifndef FATPAK_BROWSER_VIEWER_H
#define FATPAK_BROWSER_VIEWER_H
#include "browse.h"
#define VIEW_AUTO  0 // ShowFileView's modes: by the file (OPEN), or FILE > OPEN AS's choice
#define VIEW_TEXT  1
#define VIEW_HEX   2
#define VIEW_TILES 3
#define VIEW_SHEET 4
// shows path read only if it's a .tiles, .tile or .2bpp file (TILEVIEW.MOD), a .csv (CSVVIEW.MOD), a .gbmap (MAPVIEW.MOD) or binary, a NUL in its first sector
// (HEXVIEW.MOD), or as mode says; returns 1 if it did and closed (the browser lists its folder again
// after), 0 to open it as text (VIEW_TEXT, or an empty file), or ACTION_OPEN + a mode from its menu's
// OPEN AS or INFO. Start in a viewer is BrowserMenu's (MENU_VIEWER, MENU_MAP), and the viewer goes on
// where it was after
unsigned char ShowFileView(char* path, const FileEntry* entry, unsigned char mode, BrowseContext* c);

#define ACTION_RENAME  1 // BrowserMenu's results besides 0 (a viewer's: go on)
#define ACTION_OPEN    2 // + a VIEW_* mode
#define ACTION_CLOSE   6 // a viewer's CLOSE
#define ACTION_REBUILD 7 // the map's FILE > REBUILD
#define MENU_SETTINGS  8 // BROWSER.MOD's menu's choices the host carries out (src/browser/browser.c's MenuAction)
#define MENU_HELP      9
#define MENU_RESTART   10 // the browser's CLOSE
#define MENU_INFO_PAGE 11 // path: the file
#define MENU_DELETE    12 // path: the file (the host asks first)
#define MENU_PASTE     13 // path: where the clipboard's goes
#define ACTION_SAVE    14 // an editor's FILE > SAVE (MENU_EDITOR, MENU_MAP)
#define ACTION_SAVE_AS 15 // the map's FILE > SAVE AS, REVERT (= MAP_SAVE_AS, MAP_REVERT)
#define ACTION_REVERT  16
#define ACTION_UNDO    17 // the map's EDIT > UNDO, REDO, DELETE (= MAP_UNDO_STATE on: MAPEDIT.MOD's)
#define ACTION_REDO    18
#define ACTION_DELETE  19
#define MENU_BROWSER 0 // BrowserMenu's modes: the browser's Start menu
#define MENU_VIEWER 2 // a viewer's Start: FILE (OPEN AS, INFO), EDIT (COPY), SETTINGS, HELP, CLOSE
#define MENU_INFO 3 // the info page's (its INFO goes on)
#define MENU_MAP 4 // the map editor's: REBUILD, SAVE, SAVE AS, REVERT too, and RESOLUTION's 512x448
#define MENU_EDITOR 5 // the tile editor's: FILE > SAVE too, after INFO
// Start's menu (BROWSER.MOD) over a viewer or the info page, what it chose carried out; c is the browser's,
// its path the folder (the viewed file is its entry)
unsigned char BrowserMenu(BrowseContext* c, unsigned char mode);
#endif
