// The PNG editor's document (pngdoc.h): its state across the modules (pixels, cells, tiles, undo: pngcell.c).
#include "pngdoc.h"

PngState s;
MapContext* m;

void PngBegin(MapContext* context) {
  unsigned int i;
  unsigned char* p = (unsigned char*)&s;
  m = context;
  Window(PNG_STATE);
  for (i = 0; i < sizeof(s); ++i) p[i] = WINDOW[i];
  PngCopy(&png, &s.info, sizeof(png));
}

void PngCopy(void* to, const void* from, unsigned int n) {
  unsigned char* d = to;
  const unsigned char* f = from;
  while (n--) *d++ = *f++;
}

void PngKeep(void) {
  unsigned int i;
  unsigned char* p = (unsigned char*)&s;
  Window(PNG_STATE);
  for (i = 0; i < sizeof(s); ++i) WINDOW[i] = p[i];
}

unsigned char PngView(void) {
  m->run = s.view == PNG_PIXEL_TOOLS ? MAP_PNG_EDIT : MAP_PNG_VIEW;
  return MAP_RUN;
}

unsigned char PngDispatch(void) {
  unsigned char state = m->state;
  if (s.magic != PNG_MAGIC || state == MAP_NEW || state == MAP_REVERT) m->run = MAP_PNG_LOAD;
  else if (state >= MAP_UNDO_STATE) { // EDIT > UNDO, REDO, DELETE
    s.request = state - MAP_UNDO_STATE + PNG_ASK_UNDO;
    s.panel = 0;
    m->state = MAP_RESUME;
    m->run = MAP_PNG_DO;
  }
  else if (state == MAP_REBUILD) m->run = MAP_PNG_EXPORT;
  else if (state == MAP_SAVE || state == MAP_SAVE_AS) m->run = MAP_PNG_SAVE;
  else if (m->leave) m->run = MAP_PNG_TOOL; // the menu's CLOSE (OPEN AS, INFO) with edits: it asks first
  else return 0;
  return MAP_RUN;
}

unsigned char* PngAt(unsigned int block, unsigned int offset) {
  Window(block + (offset >> 9));
  return WINDOW + (offset & 511);
}

unsigned int PngTimes(unsigned char a, unsigned char b) {
  unsigned int r = 0, x = a;
  for (; b; b >>= 1, x <<= 1) if (b & 1) r += x;
  return r;
}

unsigned int PngCellIndex(unsigned char x, unsigned char y) { return PngTimes(y, s.cols) + x; }
