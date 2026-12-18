// GIFPLAY: a GIF's frames played in the PNG editor's cell view (lib/pngdoc.h), from the panel's PLAY (PNGTOOL.MOD,
// through PNGDO.MOD). Every frame's tiles together (lib/pngscan.c: each different one once, up to 256) in
// PSRAM scratch, each frame's tile numbers after the last's; then the frames in turn, each for its delay (PNG_DELAYS:
// centiseconds; under 2, 10 as browsers do), the BG map's cells that change written (the camera as the view left
// it). A pauses and plays; left and right (paused) step a frame; Select ends it on the frame shown, for editing:
// back to the panel (that frame's own tiles made, the editor's as they were if it's the one edited; undo starts
// again on another); Start the same, then the menu. Too many tiles together: a box, then the panel.
#include "lib/pngscan.h"
#include "lib/pngshow.h"
#include "lib/text.h"

#define X_TILES PNG_SCRATCH // the frames' tiles together (8 blocks)
#define X_MAP (PNG_SCRATCH + 8) // each frame's tile numbers, a byte a cell (55 blocks)
#define X_MAP_SIZE (55u * 512)
#define BEHIND 8 // frames skipped at most to catch up

static unsigned char band[512], row[PNG_MAX_SIDE]; // (lib/pngscan.c's: a GIF's row is a byte a pixel)
static unsigned char frame, shown, playing, last;
static unsigned int cells, acc, due, edit_tiles, all_tiles;
static char text[40];

static unsigned int Base(unsigned char f) { // frame f's first cell in X_MAP
  unsigned int b = 0;
  for (; f; --f) b += cells;
  return b;
}

static void Due(void) { // the shown frame's delay, in thirds of a centisecond (a Game Boy frame is 5)
  unsigned char* e = PngAt(PNG_DELAYS, (unsigned int)frame << 1);
  unsigned int d = e[0] | (unsigned int)e[1] << 8;
  if (d < 2) d = 10;
  if (d > 8000) d = 8000;
  due = (d << 1) + d;
}

static unsigned char Build(void) { // every frame's tiles and cells; 0 if they need over 256 tiles or X_MAP
  unsigned char f;
  s.tiles = 0;
  png_tiles_block = X_TILES;
  png_map_block = X_MAP;
  png_map_at = 0;
  for (f = 0; f < s.frames; ++f, png_map_at += cells) {
    if (png_map_at + cells > X_MAP_SIZE) return 0;
    s.rows_block = PNG_ROWS + PngTimes(f, s.frame_blocks);
    png_seen = 15; // (the greys are the inks')
    if (!PngCells()) return 0;
  }
  return 1;
}

static void Put(unsigned char x, unsigned char y, unsigned char t) {
  unsigned char* to = BG_MAP + ((unsigned int)y << 5) + x;
  VPut(to, t);
  if (gbc) {
    VBK = 1;
    VPut(to, t < 128 ? 8 : 0); // (tiles 0-127 in bank 1)
    VBK = 0;
  }
}

static void Draw(unsigned char all) { // frame's cells that differ from the shown one's (all: every one)
  unsigned int a = Base(frame), b = Base(shown), k = 0;
  unsigned char x, y, t;
  for (y = 0; y < s.rows; ++y)
    for (x = 0; x < s.cols; ++x, ++k)
      if ((t = *PngAt(X_MAP, a + k)) != *PngAt(X_MAP, b + k) || all) Put(x, y, t);
  shown = frame;
}

static void Footer(void) {
  char* end = PutText(text, Str(playing ? S_PNG_PLAYING : S_PNG_PAUSED));
  *end++ = ' ';
  end = PutNumber(end, frame + 1);
  *end++ = '/';
  end = PutNumber(end, s.frames);
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

static void Step(unsigned char back) {
  if (back) frame = frame ? frame - 1 : s.frames - 1;
  else frame = frame + 1 == s.frames ? 0 : frame + 1;
}

static unsigned char Now(void) { return (unsigned char)ModStat(MODULE_STAT_FRAMES); }

// the editor's tiles and cells again: the shown frame's (made, if it isn't the one edited)
static void Restore(void) {
  png_tiles_block = PNG_TILES;
  png_map_block = PNG_MAP;
  png_map_at = 0;
  s.tiles = edit_tiles;
  if (frame != s.frame) {
    s.frame = frame;
    s.undos = s.redos = 0; // (undo's steps are the frame's cells)
    png_seen = 15;
    s.rows_block = PNG_ROWS + PngTimes(frame, s.frame_blocks);
    PngCells(); // (fewer than all the frames' together)
  }
  s.rows_block = PNG_ROWS + PngTimes(s.frame, s.frame_blocks);
}

static unsigned char Panel(void) { // back to the panel over the cell view
  s.request = PNG_ASK_PANEL;
  PngKeep();
  m->run = MAP_PNG_TOOL;
  return MAP_RUN;
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char key, now, n;
  unsigned int t, x;
  PngBegin(context);
  m->state = MAP_RESUME;
  ShowBegin();
  png_band = band;
  png_row = row;
  cells = PngTimes(s.rows, s.cols);
  edit_tiles = s.tiles;
  if (!Build()) {
    Restore();
    ModBox(Str(S_PNG_MANY_TILES));
    while (!ModKey());
    ModHideBox();
    return Panel();
  }
  all_tiles = s.tiles;
  ShowScroll(1); // (the panel away)
  SPRITE[0] = 0; // (the cursor)
  for (t = 0; t < all_tiles; ++t) {
    if (gbc) VBK = t < 128;
    VTile((unsigned char*)(t < 128 ? 0x9000 + (t << 4) : 0x8000 + (t << 4)), PngAt(X_TILES, t << 4));
    VBK = 0;
  }
  if (!gbc && all_tiles == 256 && edit_tiles < 256) // (DMG: all 256, the backdrop's tile 255 one of them: 0, as Show's)
    for (x = 0; x < 1024; ++x)
      if ((x & 31) >= s.cols || (x >> 5) >= s.rows) VPut(BG_MAP + x, 0);
  frame = shown = s.frame;
  Draw(1);
  playing = 1;
  Footer();
  Due();
  acc = 0;
  last = Now();
  while (1) {
    key = ModKey(); // (a frame each)
    ShowScroll(1);
    if (key == KEY_MENU || key == KEY_INFO) break;
    if (key == KEY_ENTER) {
      playing ^= 1;
      acc = 0;
      Footer();
    }
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
      playing = 0;
      Step(key == KEY_LEFT);
      Draw(0);
      Due();
      Footer();
    }
    now = Now();
    n = now - last;
    last = now;
    if (!playing) continue;
    acc += ((unsigned int)n << 2) + n;
    if (acc < due) continue;
    for (n = 0; acc >= due && n < BEHIND; ++n) { // behind: frames skipped, not slowed
      acc -= due;
      Step(0);
      Due();
    }
    if (n == BEHIND) acc = 0; // (far behind: from now)
    Draw(0);
    Footer();
  }
  Restore();
  if (key == KEY_MENU) {
    m->run = MAP_PNG_VIEW; // (the view draws it all after the menu)
    PngKeep();
    return VIEW_MENU;
  }
  Show();
  return Panel();
}
