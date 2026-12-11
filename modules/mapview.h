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

#define MAP_NEW   0 // state: the first run
#define MAP_BUILT 1 // the host built it: result and status say how that went
#define MAP_LARGE 2 // it didn't: a large file is open (the assembler works in its add buffer)
#define MAP_RESUME 3 // after Start's menu (VIEW_MENU, modules/view.h): the view where it was
#define MAP_PARSED 4 // MAPIMG.MOD built the v2 map's image: view it, where view says
// the map's FILE menu (src/browser/viewer.h's ACTION_* of the same numbers, which the host passes on as states)
#define MAP_REBUILD 7  // REBUILD: build it again (a v2 map: its image again, the stamps read again)
#define MAP_SAVE 14    // SAVE (a v2 map)
#define MAP_SAVE_AS 15 // SAVE AS: the name AskName gave in MAP_SAVE_NAME (MAPVIEW.MOD leaves the map's there)
#define MAP_REVERT 16  // REVERT: read it again, edits let go
#define MAP_SAVE_NAME(m) ((char*)&(m)->build) // SAVE AS's name (FS_NAME_SIZE): build is a v1 map's only

typedef struct {
  const char* dir;      // in: the map's folder from the root ("/beisbolgb/maps", "" at the root)
  const char* name;     // in: its name ("Overworld.gbmap")
  unsigned char state;  // in: MAP_NEW, MAP_BUILT or MAP_LARGE
  unsigned char result; // in with MAP_BUILT: RunModule's for ASM.MOD or LINK.MOD, else FileWriteImage's (FRESULT)
  unsigned char status; // in with MAP_BUILT and result 0: their module_status (an ASM_ERR_*), 0 if it built
  AsmContext build;     // out with MAP_BUILD: ASM.MOD's, ASM_TEXT | ASM_LOOSE, the wrapper in PSRAM
  unsigned char full;   // in: SETTINGS > FULL SCREEN: no bars
  unsigned char hires;  // in: SETTINGS > RESOLUTION is 512x448 (SGB fullscreen)
  unsigned char kept;   // in with MAP_RESUME: the map is still on screen (GBC, SGB fullscreen), only a box covered it
  unsigned char view[8]; // in with MAP_RESUME, out with VIEW_MENU: where the view is (its chunk, tile, pixel, map offsets, resolution)
  unsigned char run;    // out with MAP_RUN: the module the host runs next (MAP_LOAD, MAP_SAVER, MAP_IMAGE), 0 for MAPVIEW.MOD
  unsigned char v2;     // the map is v2: MAPLOAD.MOD's document (modules/lib/mapdoc.h) has it
} MapContext;
#endif
