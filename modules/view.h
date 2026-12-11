#ifndef FATPAK_MODULE_VIEW_H
#define FATPAK_MODULE_VIEW_H
// The read only viewers' (HEXVIEW, TILEVIEW, CSVVIEW, MAPVIEW, FILEINFO) Start: the module returns VIEW_MENU,
// the host shows its menu (FILE, EDIT, SETTINGS, HELP, CLOSE: src/browser/browser.c's BrowserMenu) and,
// unless that closed it, runs the module again to go on where it was
#define VIEW_MENU 0xFE // ModuleMain's result (module_status)
#define VIEW_TOOLS 0xFD // the tile editor's: its other module next (modules/tiles.h)

// HEXVIEW's, TILEVIEW's and CSVVIEW's context (the viewers' too: name and dir are set for TILEVIEW and on) (src/browser/viewer.c's ShowFileView): the file's size; where the
// view is, kept across the menu (0 the first time)
typedef struct {
  unsigned long size;
  unsigned long top, cursor; // HEXVIEW's byte offsets; TILEVIEW's first tile on the sheet and the selected one
  unsigned char hires; // SETTINGS > RESOLUTION is 512x448 (TILEVIEW in SGB fullscreen)
  unsigned int records, columns; // CSVVIEW's index in PSRAM (0 records: not read yet, the rest unset)
  unsigned int row, col, top_row, left_col, anchor_row, anchor_col; // its active cell, view and range's anchor
  unsigned char ranged; // a range from the anchor is selected
  const char* name; // CSVVIEW, ANIMVIEW, TMAPVIEW: the file's name in its folder, which the host sets as module_dir (ModLoad)
  const char* dir; // TMAPVIEW: that folder ("/beisbolgb/img/coaches"), for a folder's set's <folder>.asm; TILEVIEW: to save
  // TILEVIEW, an editor (with TILETOOL: modules/tiles.h): its menu has FILE > SAVE (MENU_EDITOR). dirty: edits not
  // saved; request: VIEW_SAVE (the menu's SAVE, TILETOOL runs to do it) or the modules' own; leave: the menu's choice
  // that leaves (CLOSE, OPEN AS, INFO) while dirty, TILETOOL running to ask about the edits first: it returns (not
  // VIEW_TOOLS or VIEW_MENU) to go, clears it to stay; redraw: what TILEVIEW draws again after TILETOOL
  unsigned char dirty, request, leave, redraw;
} ViewContext;
#define VIEW_SAVE 1 // ViewContext.request (modules/tiles.h has the rest)
#endif
