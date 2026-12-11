#ifndef FATPAK_MODULE_TILES_H
#define FATPAK_MODULE_TILES_H
// The tile editor's two modules (one page can't hold it): TILEVIEW.MOD (modules/tileview.c: the view, the
// cursor, A's tools) and TILETOOL.MOD (modules/tiletool.c: the tool panel and its actions, undo, saving, the
// edits kept or let go when leaving). TILEVIEW returns VIEW_TOOLS with a request for TILETOOL, which returns
// VIEW_TOOLS (TILEVIEW again) when done; the host (src/browser/viewer.c's ViewModules) runs whichever's asked for.
// What they share: the file in PSRAM, the editor's state there (TileMeta), the GB's rows (lib/tiles.c).
#include "../build/modules/sdk.h"
#include "view.h"

// VIEW_TOOLS (view.h), ModuleMain's result: the other module next (ViewContext.request says what for)
// ViewContext.request: VIEW_SAVE (the menu's FILE > SAVE), or TILEVIEW's for TILETOOL
#define VIEW_PANEL 2 // Select: the tool panel (GB only: not in SGB fullscreen yet)
#define VIEW_UNDO 3 // Ctrl+Z, Ctrl+Y
#define VIEW_REDO 4
// ViewContext.redraw, TILETOOL's for TILEVIEW: 0 everything
#define TILE_SHEET 1 // the screen as TILETOOL left it but the panel's rows: the sheet again
#define TILE_FOOTER 2 // the footer's message stays

// the GB's rows: the 8x tile in text rows 1-8 (0 and 9 frame it), the sheet from SHEET_ROW
#define ZOOM 2 // first column of the 8x tile
#define BIG_COL 13 // 2x tile, beside zoom rows BIG_Y and BIG_Y + 1
#define BIG_Y 3
#define SMALL_COL 16 // 1x tile, beside the 2x tile's lower half
#define SHEET_COL 2
#define SHEET_ROW 10
#define SHEET_ROWS (TB_ROWS - 2 - SHEET_ROW) // the tool panel's 5 rows leave its first

// PSRAM (the viewers' blocks: one viewer runs at a time)
#define SNES_BLOCK 0x0200 // TILEVIEW in SGB fullscreen: the SNES's tiles, 32 a block, 8 blocks
#define META_BLOCK 0x0208 // TileMeta
#define UNDO_BLOCK 0x0210 // UNDOS steps of 32 bytes: the tile's number, then (at 16) its bytes before the step
#define UNDOS 128
#define TILE_BLOCK 0x0220 // the file, if it fits, to $02FF (112 KiB, 7168 tiles)
#define TILE_BLOCKS 0xE0

// the tool panel's buttons (lib/tools.h), in their strings' order (S_TOOL_WHITE on) and, from the pencil,
// their icons' (lib/tool_icons.h): A's tools are TileMeta's tool
#define B_BLACK 3 // 0-3: the colours
#define B_PENCIL 4
#define B_FILL 5
#define B_PICKER 6
#define B_UNDO 7
#define B_REDO 8
#define B_FLIP_H 9
#define B_FLIP_V 10
#define B_ROTATE 11
#define B_SHIFT_L 12
#define B_SHIFT_R 13
#define B_SHIFT_U 14
#define B_SHIFT_D 15
#define B_COPY 16
#define B_PASTE 17

#define META_MAGIC 0x7E
typedef struct { // META_BLOCK, across both modules and the menu
  unsigned char magic, editable; // META_MAGIC once the file's read; it's in PSRAM, to edit (else ModRead's)
  unsigned char color, tool, x, y; // the pencil's colour, A's tool, the cursor in the tile
  unsigned char head, undos, redos; // the undo ring's next step, the steps there are to undo and to redo
  unsigned char clipped, clip[16]; // a copied tile
  unsigned char row, index; // the panel's highlight (Tools)
} TileMeta;

extern TileMeta m;
extern ViewContext* v;
extern unsigned char out[TB_COLS * 16]; // a row of tiles for ModTiles
extern unsigned char tile[16]; // the selected tile
extern unsigned int count, current, first; // tiles, the selected one, the sheet's first (a multiple of 16)

void TilesBegin(ViewContext* context); // the context's and TileMeta's (as it was, if the file's been read)
void TilesKeep(void); // the view into the context, TileMeta into PSRAM
unsigned char* TileAt(unsigned int t); // tile t's bytes in PSRAM
void Fetch(unsigned int t, unsigned char* dest, unsigned char n); // up to 128 bytes from tile t (a multiple of 8 for 128)
void Store(void); // the selected tile into PSRAM: dirty
unsigned char Get(const unsigned char* t, unsigned char x, unsigned char y); // a pixel's colour
void Set(unsigned char x, unsigned char y, unsigned char c); // the selected tile's
void Push(void); // an undo step: the selected tile before it changes
unsigned char* UndoStep(unsigned char i);
void Clear(void); // out
void Frame(unsigned char row, unsigned char line); // a row of the 8x tile's frame: line 7 above it, line 0 below
void Big(unsigned char half); // the 2x tile's half into out
unsigned char* Cell(unsigned char col); // out's
void ZoomRow(unsigned char y); // the 8x tile's line y, the cursor's pixel framed, the copies beside it
void SheetRow(unsigned char r); // the sheet's row r from first, the selected tile inverted
#endif
