#ifndef FATPAK_MODULE_TOOLS_H
#define FATPAK_MODULE_TOOLS_H
// The image editors' tool panel (Select opens it, as the OSK in the text editor): TOOLS_ROWS raw tile rows
// (ModTiles) at the bottom of the view, where the OSK goes. A separator row, then two rows of 16x16 buttons
// from a layout of TOOLS_ENTRIES ids a row: a button's id (below TOOL_GAP), or TOOL_GAP for an 8 pixel space;
// a row's buttons and gaps fill TB_COLS. The module draws each button (ToolsButton) and says which are active
// (ToolsActive: its colour, its tool), which get a frame; the highlighted one is inverted. The d-pad moves the
// highlight, A picks it (ToolsKey). TILEVIEW's now, the tilemap editor's next.
#include "../../build/modules/sdk.h"

#define TOOLS_ROWS 5 // OSK_ROWS: the separator, two rows of buttons, two text rows each
#define TOOLS_ENTRIES 11 // a layout row's: buttons and gaps
#define TOOL_GAP 0xFE
#define TOOL_NONE 0xFF // ToolsKey: nothing picked

typedef struct {
  const unsigned char* layout; // 2 rows of TOOLS_ENTRIES
  unsigned char row, index; // the highlighted button: its row (0, 1) and entry
} Tools;

// the module's: button id's 16x16 2bpp art into art (64 bytes: the top left tile, top right, bottom left, bottom
// right); 1 if the highlight inverts it, 0 if the module drew it highlighted itself (lit: the highlight's)
unsigned char ToolsButton(unsigned char id, unsigned char lit, unsigned char* art);
unsigned char ToolsActive(unsigned char id); // 1: framed (the current colour or tool)

void ToolsRow(Tools* t, unsigned char r, unsigned char* out); // panel row r (0 to TOOLS_ROWS - 1): TB_COLS tiles
unsigned char ToolsId(const Tools* t); // the highlighted button's id
// a key: the arrows move the highlight (1 bit set in the result's high byte: its rows to draw again: 1 << row),
// A (KEY_ENTER) returns the button's id; else TOOL_NONE
unsigned int ToolsKey(Tools* t, unsigned char key);
#define TOOLS_MOVED(r) ((r) >> 8)
#define TOOLS_PICKED(r) ((unsigned char)(r))
void ToolsIcon(unsigned char icon, unsigned char* art); // a 1bpp icon (tool_icons.h's tool_icons) as art, ink on white
#endif
