// PNGDO: the PNG editor's edits (lib/pngdoc.h), run with PngState.request: PNG_ASK_UNDO, PNG_ASK_REDO (Ctrl+Z,
// Ctrl+Y, EDIT > UNDO and REDO, the panel's buttons), PNG_ASK_DELETE (EDIT > DELETE: the cursor's cell white),
// and the panel's PNG_DO_*: the cursor's cell flipped, rotated, shifted (the pixels pushed off coming back on
// the other side) or given its next palette (an indexed image: each index + 4, past the palette the first); a
// GIF's next frame instead, which PNGLOAD.MOD shows (its tiles made again, lib/pngscan.c; undo starts again).
// Then the panel again if the edit came from it over the cell view (PngState.panel), else the view, which
// draws everything.
#include "lib/pngdoc.h"

static unsigned int old[64];

static void Transform(unsigned char id) {
  unsigned char x, y, fx, fy, i, v;
  unsigned int* pixels = png_cell;
  PngCell(s.x, s.y, pixels, 0);
  for (i = 0; i < 64; ++i) old[i] = pixels[i];
  for (y = 0; y < 8; ++y)
    for (x = 0; x < 8; ++x) {
      fx = x;
      fy = y;
      if (id == PNG_DO_FLIP_H) fx = 7 - x;
      else if (id == PNG_DO_FLIP_V) fy = 7 - y;
      else if (id == PNG_DO_ROTATE) { fx = y; fy = 7 - x; } // clockwise
      else if (id == PNG_DO_SHIFT_L) ++fx;
      else if (id == PNG_DO_SHIFT_R) --fx;
      else if (id == PNG_DO_SHIFT_U) ++fy;
      else if (id == PNG_DO_SHIFT_D) --fy;
      i = (y << 3) + x;
      pixels[i] = old[((fy & 7) << 3) + (fx & 7)];
      if (id == PNG_DO_PALETTE) { // (a grey image: nothing)
        v = (unsigned char)pixels[i] + 4;
        if (png.type == PNG_INDEXED) pixels[i] = v < png.palette && v >= 4 ? v : v & 3;
      }
      else if (id == PNG_ASK_DELETE) pixels[i] = PngPaint(pixels[i], 0, 0);
    }
  for (i = 0; i < 64 && pixels[i] == old[i]; ++i);
  if (i == 64) return;
  for (i = 0; i < 64; ++i) old[i] = pixels[i]; // (PngPush reads the cell into png_cell)
  PngPush(s.x, s.y, 0);
  PngCell(s.x, s.y, old, 1);
  PngRefresh(s.x, s.y);
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char request;
  PngBegin(context);
  request = s.request;
  s.request = 0;
  m->state = MAP_RESUME;
  if (s.magic == PNG_MAGIC) {
    if (request == PNG_ASK_UNDO || request == PNG_ASK_REDO) PngUndo(request == PNG_ASK_REDO);
    else if (request == PNG_DO_PALETTE && png.type == PNG_GIF) { // PNGLOAD.MOD's: it has the scan
      s.request = request;
      PngKeep();
      m->run = MAP_PNG_LOAD;
      return MAP_RUN;
    }
    else if (request) Transform(request);
  }
  if (s.panel) {
    s.panel = 0;
    s.request = PNG_ASK_PANEL;
    PngKeep();
    m->run = MAP_PNG_TOOL;
    return MAP_RUN;
  }
  PngKeep();
  return PngView();
}
