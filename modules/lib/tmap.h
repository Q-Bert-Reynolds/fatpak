#ifndef FATPAK_MODULE_TMAP_H
#define FATPAK_MODULE_TMAP_H
// The tilemap editor's two modules, as the tile editor's (modules/tiles.h): TMAPVIEW.MOD (modules/tmapview.c:
// reading the image, the view, the cursor, A's tools) and TMAPTOOL.MOD (modules/tmaptool.c: the tool panel, undo,
// saving, the edits kept or let go when leaving). TMAPVIEW returns VIEW_TOOLS with a request for TMAPTOOL, which
// returns VIEW_TOOLS (TMAPVIEW again) when done; the host (src/browser/viewer.c's ViewModules) runs whichever's
// asked for. What they share: the image in PSRAM, the editor's state there (TmapState), the BG map's cells.
#include "../../build/modules/sdk.h"
#include "psram.h"
#include "../view.h"

// ViewContext.request (VIEW_SAVE: the menu's FILE > SAVE), TMAPVIEW's for TMAPTOOL
#define TMAP_PANEL 2 // Select: the tool panel
#define TMAP_UNDO 3 // Ctrl+Z, Ctrl+Y
#define TMAP_REDO 4
// ViewContext.redraw, TMAPTOOL's for TMAPVIEW: 0 everything (the tiles, colours and cells)
#define TMAP_KEPT 1 // the screen as TMAPTOOL left it
#define TMAP_CELLS 2 // the cells again (undo)
#define TMAP_FOOTER 4 // the footer's message stays

// PSRAM (the viewers' blocks)
#define ASM_BLOCK 0x0200 // the .asm, up to ASM_BLOCKS
#define ASM_BLOCKS 16
#define TIL 0x0210 // the tiles file, 256 tiles
#define OUT 0x0218 // the tiles as drawn (a _2x image's doubled), 32 a block; BACKDROP the last
#define MAP 0x0220 // the tilemap, up to 1024 entries
#define PAL 0x0222 // a palette a cell (rows * cols, a _2x image's before doubling)
#define STATE 0x0224 // TmapState
#define QUEUE 0x0228 // the fill's cells to look around, x and y, up to 1024 (4 blocks)
#define UNDO 0x0230 // UNDOS copies of the map before an edit, 2 blocks each
#define UNDOS 32
#define BACKDROP 255

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal

// the tool panel's buttons (lib/tools.h): the page's tiles, then A's tools and the rest, in their strings' order
// (S_TOOL_PENCIL on to REDO, then S_TOOL_PREV on)
#define PAGE 10 // tiles a page of the panel: buttons 0-9
#define B_PENCIL 10
#define B_FILL 11
#define B_PICKER 12
#define B_UNDO 13
#define B_REDO 14
#define B_PREV 15
#define B_NEXT 16
#define B_REPLACE 17

#define TMAP_MAGIC 0x7D
typedef struct { // STATE, across both modules and the menu
  unsigned char magic; // TMAP_MAGIC once the image's read
  unsigned char rows, cols, palettes, doubled; // the .asm's (palettes: RGB lines read, 2 a palette)
  unsigned int tiles; // the tiles file's, for the footer
  unsigned char colors[64]; // 8 palettes of 4 BGR555 colours
  int cam_x, cam_y; // the view's top left in the map's pixels (negative: centred)
  unsigned char x, y; // the cursor's cell
  unsigned char tile, tool, page; // the pencil's tile, A's tool, the panel's page of tiles
  unsigned char head, undos, redos; // the undo ring's next copy, the copies there are to undo and to redo
  unsigned char row, index; // the panel's highlight (Tools)
} TmapState;

extern TmapState s;
extern ViewContext* v;
extern unsigned char gbc, sgb;

#ifdef HOST_TEST
#define VBK host_vbk
#define BGP host_bgp
#else
#define VBK (*(volatile unsigned char*)0xFF4F)
#define BGP (*(volatile unsigned char*)0xFF47)
#endif
#define BG_MAP ((unsigned char*)0x9800)
#define PANEL_MAP ((unsigned char*)0x9C00) // the panel's rows (ModBackground mode 5), its tiles at $8000
#define PANEL_TILE 42 // the panel's tiles from 42 ($8000 mode: DMG past the bars' 2-41; GBC bank 1), 20 a row
#define PANEL_LINE (PANEL_TILE + 80) // the separator's one tile
#define CURSOR_TILE 127 // the cursor sprite's (GBC bank 1)
#define SPRITE ((unsigned char*)(OAM_BUFFER + MODULE_SPRITE * 4)) // y, x, tile, attributes

void TmapBegin(ViewContext* context); // the context's, and TmapState as it was (v->records: it's been read)
void TmapKeep(void); // TmapState into PSRAM
unsigned char* At(unsigned int block, unsigned int offset);
unsigned int Times(unsigned char a, unsigned char b); // (no SDK multiply)
unsigned int Cell(int x, int y); // the map's cell x, y (past the map: the backdrop) as tile << 8 | palette
void PutCell(unsigned char x, unsigned char y); // the BG map's cell (the map at its top left): tile and GBC attributes
void Cells(void); // the BG map's 32x32 cells
unsigned char Background(unsigned char mode); // ModBackground at the camera (mode 1, 5 with the panel); the buttons held
void Hide(void); // the cursor sprite
void Snapshot(unsigned char swap); // the map into the undo ring's copy at head, or swapped with it
void Push(void); // an undo step: the map before an edit
void VPut(unsigned char* to, unsigned char value); // a byte to VRAM outside mode 3
void VTile(unsigned char* to, const unsigned char* from); // 16 bytes
#endif
