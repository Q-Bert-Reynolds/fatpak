// PNGSGB: the PNG editor's cell view in SGB fullscreen (lib/pngdoc.h, lib/pngshow.h), for viewing only: the
// SNES's 256x224 map (ModBackground's modes 4-7, src/sgb/display.asm's FsBackground), the d-pad scrolling it a
// pixel a frame (four with B held), a row of cells drawn as it comes into view. A or Select says it's a view;
// Start: the host's menu (VIEW_MENU, then PNGVIEW.MOD, which comes here again).
#include "lib/pngshow.h"
#include "lib/text.h"

#define SNES_CELLS 4 // ModBackground's in SGB fullscreen: a row of cells
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours
#define SGB_COLS 33 // the SNES's view: 256x224, a cell more each way
#define SGB_ROWS 29

static char text[48];
static unsigned int max_x, max_y; // the camera's limit (an image smaller than the view: its centred place)

static void Say(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

// "160x144 90 tiles", " *" after unsaved edits
static void Footer(void) {
  char* end = PutNumber(text, png.width);
  *end++ = 'x';
  end = PutNumber(end, png.height);
  *end++ = ' ';
  end = PutNumber(end, s.tiles);
  *end++ = ' ';
  end = PutText(end, Str(S_PNG_CELLS));
  if (m->dirty) end = PutText(end, " *");
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// the view's range: an image smaller than it centred, else 0 to the image less the view
static void Range(unsigned int image, unsigned int view, int* at, unsigned int* max) {
  if (image <= view) *at = (int)(*max = (unsigned int)-(int)((view - image) >> 1));
  else {
    *max = image - view;
    if (*at < 0 || *at > (int)*max) *at = 0;
  }
}

// --- SGB fullscreen ------------------------------------------------------------------------------

static void SnesRow(int y) { // the SNES map's row for the image's row y, its 33 cells from the view's left
  int x = s.cam_x >> 3, end = x + SGB_COLS;
  ModBackground(SNES_CELLS, (unsigned int)((unsigned char)x & 63) << 8 | ((unsigned char)y & 31));
  for (; x != end; ++x) ModBackground(SNES_CELL, ShowCell(x, y) & 0xFF07);
}

static void Scroll(void) {
  unsigned char pressed, held = 0, step, i;
  int was, now, r;
  ShowScroll(1);
  for (i = 0; i < 8; ++i) {
    Window(PNG_TILES + i);
    ModBackground(SNES_TILES, i << 5);
  }
  ModBackground(SNES_COLORS, (unsigned int)s.colors);
  for (r = (s.cam_y - 8) >> 3, i = 0; i < SGB_ROWS; ++i, ++r) SnesRow(r);
  ShowScroll(1);
  Footer();
  while (1) {
    pressed = held & PADF_DPAD ? 0 : ModFrame();
    held = ShowScroll(1);
    if ((pressed & PADF_START) || (unsigned char)ModEvent() == KEY_ESCAPE) return;
    if (pressed & (PADF_A | PADF_SELECT)) Say(S_PNG_FULL_SCREEN);
    step = held & PADF_B ? 4 : 1;
    was = (s.cam_y - 8) >> 3;
    if ((held & PADF_RIGHT) && (int)max_x > 0) s.cam_x = s.cam_x + step > (int)max_x ? (int)max_x : s.cam_x + step;
    else if ((held & PADF_LEFT) && (int)max_x > 0) s.cam_x = s.cam_x < step ? 0 : s.cam_x - step;
    if ((held & PADF_DOWN) && (int)max_y > 0) s.cam_y = s.cam_y + step > (int)max_y ? (int)max_y : s.cam_y + step;
    else if ((held & PADF_UP) && (int)max_y > 0) s.cam_y = s.cam_y < step ? 0 : s.cam_y - step;
    now = (s.cam_y - 8) >> 3;
    if (now != was) { // a row coming into view
      SnesRow(now > was ? now + SGB_ROWS - 1 : now);
      ShowScroll(1);
    }
  }
}

unsigned char ModuleMain(MapContext* context) {
  PngBegin(context);
  ShowBegin();
  Range((unsigned int)s.cols << 3, 256, &s.cam_x, &max_x);
  Range((unsigned int)s.rows << 3, (unsigned int)(unsigned char)ModStat(MODULE_STAT_ROWS) << 3, &s.cam_y, &max_y);
  ModHideBox();
  Scroll();
  m->run = MAP_PNG_VIEW; // (the view again after the menu)
  PngKeep();
  return VIEW_MENU;
}
