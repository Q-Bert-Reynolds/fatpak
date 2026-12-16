// The map editor's numbered records by name (mapsym.h): MapNth.
#include "../../build/modules/sdk.h"
#include "mapsym.h"

unsigned char map_sym_count;

unsigned int MapNth(unsigned char kind, unsigned char k) {
  unsigned int i, lines, found = NO_STRING;
  unsigned char n = 0;
  Window(MAP_DOC);
  lines = ((MapDoc*)WINDOW)->lines;
  for (i = 0; i < lines; ++i)
    if (MapLine(i)[LINE_KIND] == kind) {
      if (n == k) found = i;
      ++n;
    }
  map_sym_count = n;
  return found;
}
