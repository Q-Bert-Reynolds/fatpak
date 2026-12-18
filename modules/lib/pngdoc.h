#ifndef FATPAK_MODULE_PNGDOC_H
#define FATPAK_MODULE_PNGDOC_H
// The PNG editor's document (notes/IMAGE_VIEWER.md), shared by its modules, which the browser runs through the
// map editor's chain (src/browser/viewer.c's ViewMap and MapModule: MapContext, MAP_RUN with run = MAP_PNG_*):
// - PNGLOAD.MOD (pngload.c): the file read and decoded into PSRAM (MAP_NEW, REVERT)
// - PNGVIEW.MOD (pngview.c): the cell view, the image on the BG map; A's cell tools
// - PNGEDIT.MOD (pngedit.c): the pixel view, the cursor's cell 8x (TILEVIEW's layout); A's pixel tools
// - PNGTOOL.MOD (pngtool.c): the tool panel (Select), the question when leaving with edits
// - PNGDO.MOD (pngdo.c): the panel's edits, undo and redo, EDIT > DELETE
// - PNGSGB.MOD (pngsgb.c): the cell view in SGB fullscreen, scrolled (no editing there)
// - PNGSAVE.MOD (pngsave.c): FILE > SAVE and SAVE AS as a PNG
// - PNGEXP.MOD (pngexp.c): FILE > REBUILD: img2rgbds.py's .tiles, .tilemap and .asm beside it
// Each returns MAP_RUN with run the next (the view: PngView()), or VIEW_MENU (the view's Start), or 0 to close.
//
// A GIF (all frames the whole image, the global palette only) is an image of type PNG_GIF: each frame its rows of
// palette indices (a filter byte 0 before each row, as a PNG's), one after another from PNG_ROWS, frame_blocks
// each; s.rows_block is the shown frame's. A pixel's shade is its palette colour's red, as img2rgbds.py reads
// a frame (PIL's frames match it for every reference GIF). PNGSAVE.MOD hands a GIF to GIFSAVE.MOD.
// The image is kept as the PNG's rows, unfiltered (their filter bytes 0), in its own colour type and depth:
// unedited pixels save as they were. Rows too big for PNG_ROWS (256x256 RGBA) go to the large-file add buffer,
// ADD_BLOCK, when no large file is open (s.rows_block says where they are). Its 8x8 cells are drawn from tiles made of them (shade per pixel,
// img2rgbds.py's), the same tile shared by the cells it fits, and on GBC the cell's palette (index / 4).
#include "../../build/modules/sdk.h"
#include "psram.h"
#include "png.h"
#include "../mapview.h"
#include "../view.h" // (VIEW_MENU)

// PSRAM (the viewers' blocks)
#define PNG_STATE 0x0200   // PngState
#define PNG_TILES 0x0201   // the cells' tiles as drawn, 256 of 16 bytes (8 blocks)
#define PNG_MAP 0x0209     // a tile number a cell, rows x cols (2 blocks)
#define PNG_ATTR 0x020B    // a palette a cell (2 blocks)
#define PNG_CLIP 0x020D    // a copied cell: 64 pixels of 2 bytes (PngGet's)
#define PNG_CHUNKS 0x020E  // the chunks kept for saving: file offset, length (with its header and CRC), 4 bytes each
#define PNG_PLTE 0x020F    // the palette's RGB bytes (2 blocks)
#define PNG_QUEUE 0x0211   // the cell fill's cells, x and y (4 blocks)
// (a GIF: PNG_CHUNKS has each frame's image data, its LZW code size byte to past its last block: start, end; then
// the file's end)
// RGB and RGBA: the colours of the pixels read (2 blocks), 4 bytes each (R, G, B, A: RGB's 255); entry 0's first
// byte is the next free entry (1 to PNG_COLOURS_MAX: full). Made as cells are read (PngCell), not at loading.
#define PNG_COLOURS 0x0215
#define PNG_COLOURS_MAX 255
#define PNG_DELAYS 0x0217  // a GIF's frames' delays: centiseconds, 2 bytes each (GIFPLAY.MOD plays them)
#define PNG_UNDO 0x0220    // PNG_UNDOS steps of 256 bytes (32 blocks)
#define PNG_UNDOS 64
#define PNG_FILE 0x0240    // the file as read (96 blocks: 48 KiB)
#define PNG_FILE_BLOCKS 96
#define PNG_ROWS 0x02A0    // the image's rows, each its filter byte and png.stride bytes (288 blocks), else ADD_BLOCK
#define PNG_ROWS_BLOCKS 288
#define PNG_SCRATCH 0x03C0 // PNGEXP.MOD's (63 blocks)
#define PNG_CHUNK_MAX 128  // kept chunks

#define PNG_MAGIC 0x50
#define PNG_CELL_TOOLS 0 // view: PNGVIEW's cells
#define PNG_PIXEL_TOOLS 1 // PNGEDIT's pixels

// A's tools (PngState.tool), in the panel's strings' order from PENCIL
#define PNG_PENCIL 4 // pixels: the colour; cells: the copied cell (a stamp)
#define PNG_FILL 5
#define PNG_PICKER 6 // pixels: the colour under it; cells: the cell copied
// PngState.request: PNG_ASK_PANEL for PNGTOOL.MOD, the rest PNGDO.MOD's edits (the panel's buttons' numbers)
#define PNG_ASK_PANEL 1
#define PNG_ASK_UNDO 2
#define PNG_ASK_REDO 3
#define PNG_ASK_DELETE 4 // the cursor's cell white
#define PNG_DO_FLIP_H 9
#define PNG_DO_FLIP_V 10
#define PNG_DO_ROTATE 11 // clockwise
#define PNG_DO_SHIFT_L 12 // the cell's pixels moved, those pushed off coming back on the other side
#define PNG_DO_SHIFT_R 13
#define PNG_DO_SHIFT_U 14
#define PNG_DO_SHIFT_D 15
#define PNG_DO_PALETTE 17 // an indexed image's cell's next palette (each index + 4; past the palette, the first);
                          // a GIF's next frame (PNGDO.MOD hands it to PNGLOAD.MOD; undo starts again)

typedef struct { // PNG_STATE, across the modules and the menu
  unsigned char magic;     // PNG_MAGIC once the image is read
  PngInfo info;            // png's (PngBegin copies it back)
  unsigned char cols, rows; // cells
  unsigned char greys[4];  // a grey image's value for each shade (0 darkest), what painting writes
  unsigned char colors[64]; // 8 GBC palettes of 4 BGR555 colours (colour 0 white)
  unsigned int tiles;      // tile numbers in use, 0 to tiles - 1
  unsigned char x, y;      // the cursor's cell
  unsigned char px, py;    // the cursor's pixel in it (the pixel view)
  int cam_x, cam_y;        // the cell view's top left in the image's pixels (negative: centred)
  unsigned char view;      // PNG_CELL_TOOLS or PNG_PIXEL_TOOLS: the view module
  unsigned char tool, color, clipped; // A's tool, the pencil's colour (0 white - 3 black), a cell's been copied
  unsigned char head, undos, redos; // the undo ring's next step, the steps to undo and to redo
  unsigned char request;   // PNG_ASK_*, PNG_DO_*: what PNGTOOL.MOD or PNGDO.MOD does
  unsigned char panel;     // PNGDO.MOD's edit came from the panel over the cell view: the panel again after it
  unsigned char row, index; // the panel's highlight
  unsigned char chunks, after; // chunks kept, the first of them after IDAT
  GitU32 rows_size;        // the rows' bytes (png.size)
  unsigned int error;      // PNGLOAD.MOD's: why it couldn't read the file (a string), for PNGVIEW.MOD to say
  unsigned int rows_block; // the rows' first block: PNG_ROWS, or ADD_BLOCK if they're bigger (a GIF: the frame's)
  unsigned char frames, frame, frame_blocks; // a GIF's frames, the one shown, the blocks of each
  unsigned char inks[4];   // a GIF's index painted for each shade (0 darkest; its red in greys)
} PngState;

extern PngState s;
extern MapContext* m;

void PngBegin(MapContext* context); // the context, PngState and png as they were
void PngKeep(void); // PngState into PSRAM
void PngCopy(void* to, const void* from, unsigned int n); // (a struct's = is memcpy, which modules can't call)
unsigned char PngView(void); // the view module's run (MAP_PNG_VIEW, MAP_PNG_EDIT) set, MAP_RUN
// The views' first step: the menu's choice or a leave carried out by the other modules (MAP_RUN, run set),
// else 0 to go on viewing
unsigned char PngDispatch(void);
unsigned char* PngAt(unsigned int block, unsigned int offset); // the byte at offset from block (selected)
unsigned int PngTimes(unsigned char a, unsigned char b); // a * b (modules can't multiply)
unsigned int PngCellIndex(unsigned char x, unsigned char y); // the cell's number, row by row

// a pixel's value: PngSample's (an index or a grey 0-255), grey + alpha with the alpha << 8, RGB and RGBA with
// their colour's PNG_COLOURS entry << 8 (its red the low byte: the shade); a GIF's its palette red | index << 8
unsigned int PngPaint(unsigned int old, unsigned char palette, unsigned char color); // colour 0-3 in old's place
// a cell's 64 pixels (PngGet's) in or out
void PngCell(unsigned char cx, unsigned char cy, unsigned int* pixels, unsigned char write);
unsigned char PngPalette(const unsigned int* pixels); // the most common index / 4, the lowest on ties
void PngTile(const unsigned int* pixels, unsigned char* tile); // the 16 bytes drawn for them
// The cell's tile and palette made again after its pixels changed: its own tile if no other cell shares it,
// else one that matches or a free one. 1 if the tile's number or bytes changed (draw it again).
unsigned char PngRefresh(unsigned char cx, unsigned char cy);

// undo: each step a cell's pixels before a change; joined: one change with the step before it (pngundo.c)
extern unsigned int png_cell[64]; // (PngRefresh's and PngPush's)
unsigned char* PngStep(unsigned char i); // step i: its cell's x, y, joined, then (at 4) 64 pixels of 2 bytes
void PngPush(unsigned char cx, unsigned char cy, unsigned char joined);
void PngUndo(unsigned char redo); // the last change (redo: the next) undone, its cells refreshed; m->dirty (pngredo.c)
#endif
