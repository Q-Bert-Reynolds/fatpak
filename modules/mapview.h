#ifndef FATPAK_MODULE_MAPVIEW_H
#define FATPAK_MODULE_MAPVIEW_H
// MAPVIEW.MOD's context (modules/mapview.c), from the browser's ViewMap (src/browser/viewer.c), shared with
// MAPLOAD.MOD and MAPSAVE.MOD (the map editor's document: modules/lib/mapdoc.h, notes/MAP_EDITOR.md).
// The host runs them with module_dir set to the map's folder, so they and ASM.MOD find the map's files
// as they would if the map were the open document.
// A v1 map (gbmapeditor's DB lines) is viewed from a cache: one without a current cache has the module
// return MAP_BUILD: the host runs ASM.MOD and LINK.MOD with build, writes the image to the cache's
// path (at MAP_PATH_BLOCK), and runs the module again with state MAP_BUILT and how that went, which
// the module reports if it failed.
// A v2 map (one macro a record, beisbolgb's src/map_format.inc) is read into the document instead: a
// module returns MAP_RUN with run set to the module the host runs next (MAP_LOAD, MAP_SAVER, MAP_IMAGE:
// ViewerPath's kinds), which returns MAP_RUN again with run 0 for MAPVIEW.MOD, or another. MAPLOAD.MOD reads
// the map (a new one, REVERT), MAPIMG.MOD builds its image (after it, REBUILD: MAP_PARSED), MAPSAVE.MOD writes
// it (FILE > SAVE, SAVE AS, MAP_SAVE_NAME's name).
#include "assembler/asm.h"

#define MAP_CACHE_SIZE (PATH_SIZE + FS_NAME_SIZE + 20) // "/GBCSYS/CACHE", the map's path, ".cache"
#define MAP_PATH_BLOCK 0x03FF // PSRAM: the cache's path, NUL ended, with MAP_BUILD
#define MAP_BUILD 1 // module_status: build it
#define MAP_RUN 2   // module_status: run the module run says (MAPVIEW.MOD if 0), the context as it is
#define MAP_LOAD 10  // run: MAPLOAD.MOD, MAPSAVE.MOD, MAPIMG.MOD (ViewerPath's kinds in src/browser/viewer.c)
#define MAP_SAVER 11
#define MAP_IMAGE 12
#define MAP_EDIT 14  // MAPEDIT.MOD: the edits and undo (request says which); from here, MapModule's strings
#define MAP_TOOL 15  // MAPTOOL.MOD: the tool panel, and the question when leaving with edits
#define MAP_CHUNK 16 // MAPCHUNK.MOD: the cursor's chunk's box (tile, palette, links, a new chunk)
#define MAP_DOOR 17  // MAPDOOR.MOD: the doors' box (from MAPCHUNK.MOD's)
// the PNG editor's (modules/lib/pngdoc.h), the same way: their strings follow S_MAPDOOR_PATH, their IDs MODULE_MAPDOOR
#define MAP_PNG_VIEW 18 // PNGVIEW.MOD: the cell view
#define MAP_PNG_EDIT 19 // PNGEDIT.MOD: the pixel view
#define MAP_PNG_TOOL 20 // PNGTOOL.MOD: the tool panel, undo, leaving with edits
#define MAP_PNG_LOAD 21 // PNGLOAD.MOD: reads the PNG (the host's first, for a .png)
#define MAP_PNG_SAVE 22 // PNGSAVE.MOD: SAVE, SAVE AS
#define MAP_PNG_EXPORT 23 // PNGEXP.MOD: REBUILD, img2rgbds.py's files for the game
#define MAP_PNG_DO 24 // PNGDO.MOD: an edit from the panel or a key (undo, a flip...)
#define MAP_PNG_SGB 25 // PNGSGB.MOD: the cell view in SGB fullscreen (view only)
#define MAP_GIF_SAVE 26 // GIFSAVE.MOD: SAVE, SAVE AS of a GIF (PNGSAVE.MOD hands it on)
#define MAP_GIF_PLAY 27 // GIFPLAY.MOD: a GIF's frames played (the panel's PLAY, through PNGDO.MOD)

#define MAP_NEW   0 // state: the first run
#define MAP_BUILT 1 // the host built it: result and status say how that went
#define MAP_LARGE 2 // it didn't: a large file is open (the assembler works in its add buffer)
#define MAP_RESUME 3 // after Start's menu (VIEW_MENU, modules/view.h): the view where it was
#define MAP_PARSED 4 // MAPIMG.MOD built the v2 map's image: view it, where view says
#define MAP_TEMPLATE 5 // MAPCHUNK.MOD wrote a new map's template into MAPLOAD.MOD's buffer (an empty file's), result
                       // and status its length: MAPLOAD.MOD reads that instead
// the map's FILE menu (src/browser/viewer.h's ACTION_* of the same numbers, which the host passes on as states)
#define MAP_REBUILD 7  // REBUILD: build it again (a v2 map: its image again, the stamps read again)
#define MAP_SAVE 14    // SAVE (a v2 map)
#define MAP_SAVE_AS 15 // SAVE AS: the name AskName gave in MAP_SAVE_NAME (MAPVIEW.MOD leaves the map's there)
#define MAP_REVERT 16  // REVERT: read it again, edits let go
#define MAP_UNDO_STATE 17 // EDIT > UNDO, REDO, DELETE (17-19: MAP_ASK_UNDO, REDO, DELETE for MAPEDIT.MOD)
#define MAP_SAVE_NAME(m) ((m)->save_name) // SAVE AS's name: build is a v1 map's only

typedef struct {
  const char* dir;      // in: the map's folder from the root ("/beisbolgb/maps", "" at the root)
  const char* name;     // in: its name ("Overworld.gbmap")
  unsigned char state;  // in: MAP_NEW, MAP_BUILT or MAP_LARGE
  unsigned char result; // in with MAP_BUILT: RunModule's for ASM.MOD or LINK.MOD, else FileWriteImage's (FRESULT)
  unsigned char status; // in with MAP_BUILT and result 0: their module_status (an ASM_ERR_*), 0 if it built
  union { // (the host's stack is nearly full under RunModule: a v1 map's build and the editor's state share)
    AsmContext build;     // out with MAP_BUILD: ASM.MOD's, ASM_TEXT | ASM_LOOSE, the wrapper in PSRAM
    struct {
    char save_name[65]; // SAVE AS's name (FS_NAME_SIZE; MAPVIEW.MOD leaves the map's there each run)
    // the editor's (a v2 map; MAPVIEW.MOD's canvas, MAPEDIT.MOD's panel and edits), kept across the menu
    unsigned char cursor[2]; // the cursor's tile from the view's chunk's top left (view[0]: 0-63, its 2x2 chunks)
    unsigned char anchor[2]; // a rectangle tool's first corner, the same way (anchor[0] MAP_NONE: none)
    unsigned char box[4];    // the selection's top left and bottom right tiles, the same way (with pick)
    unsigned char pick;      // the selected object: its index in pick_chunk's background list, MAP_NONE: none
    unsigned char pick_chunk;
    unsigned char tool;      // A's: MAP_TOOL_*
    unsigned char tile, pal, stamp; // the tile tools' tile and palette, the stamp tools' stamp (MapDoc's table)
    unsigned char request;   // MAPVIEW.MOD's for MAPEDIT.MOD (MAP_RUN with MAP_EDIT): MAP_ASK_*
    unsigned char dirty;     // edits not saved
    unsigned char leave;     // the menu's choice that leaves (ACTION_*) while dirty: MAPEDIT.MOD asks first
    unsigned char coll;      // the collision tool's collision (map_loader.inc's MAP_COLLISION_* >> 4), and
    unsigned char extra;     // its extra byte (a door, text, ledge or script number) where it has one
    unsigned char overlay;   // collision shown over the map: each cell's collision's letter (COLLISION_GLYPHS)
    unsigned char page;      // the panel's top row: 0 the drawing tools, 1 collision and draw order
    }; // (MAPLOAD.MOD sets them again after a build: MAP_BUILT)
  };
  unsigned char full;   // in: SETTINGS > FULL SCREEN: no bars
  unsigned char hires;  // in: SETTINGS > RESOLUTION is 512x448 (SGB fullscreen)
  unsigned char kept;   // in with MAP_RESUME: the map is still on screen (GBC, SGB fullscreen), only a box covered it
  unsigned char view[8]; // in with MAP_RESUME, out with VIEW_MENU: where the view is (its chunk, tile, pixel, map offsets, resolution)
  unsigned char run;    // out with MAP_RUN: the module the host runs next (MAP_LOAD, MAP_SAVER, MAP_IMAGE), 0 for MAPVIEW.MOD
  unsigned char v2;     // the map is v2: MAPLOAD.MOD's document (modules/lib/mapdoc.h) has it
} MapContext;
#define MAP_NONE 0xFF

// MapContext.tool, A's on the canvas (the panel's buttons in that order: MAPEDIT.MOD's layout)
#define MAP_TOOL_SELECT 0 // picks the object under the cursor, again for the one under it
#define MAP_TOOL_TILE 1   // a tile, then a rectangle of tiles (two corners)
#define MAP_TOOL_TILES 2
#define MAP_TOOL_STAMP 3  // a stamp, then repeated over a rectangle
#define MAP_TOOL_STAMPS 4
#define MAP_TOOL_PICK 5   // takes the tile and palette, or the stamp, under the cursor
#define MAP_TOOL_MOVE 6   // the selection's top left to the cursor
#define MAP_TOOL_COPY 7   // a copy of the selection there
#define MAP_TOOL_COLLIDE 8 // a collision-only rectangle (COLLISION, COLLISION_FILL) of coll and extra
#define MAP_RECT_TOOL(t) ((t) == MAP_TOOL_TILES || (t) == MAP_TOOL_STAMPS || (t) == MAP_TOOL_COLLIDE)
// the overlay's letters (ui_font's tiles: ASCII) by collision: none, solid, water, door, text, ledge, grass,
// script, team, item
#define COLLISION_GLYPHS " SWDTLG!@I"
// MapContext.request
#define MAP_ASK_PANEL 1 // Select: the tool panel
#define MAP_ASK_APPLY 2 // A with a tool other than SELECT, at the cursor (from anchor if it's a rectangle's)
#define MAP_ASK_UNDO 3  // Ctrl+Z, Ctrl+Y, EDIT > UNDO, REDO
#define MAP_ASK_REDO 4
#define MAP_ASK_DELETE 5 // Delete, EDIT > DELETE: the selection
#define MAP_SAID 6      // MAPEDIT.MOD's for MAPVIEW.MOD: the footer has its message (kept till the cursor moves)
#define MAP_ASK_EARLIER 7 // the panel's: the selection drawn one earlier, one later (MAPEDIT.MOD's)
#define MAP_ASK_LATER 8
#define MAP_ASK_COLLIDE 9 // the panel's: the selection's collision becomes coll (and extra)
#endif
