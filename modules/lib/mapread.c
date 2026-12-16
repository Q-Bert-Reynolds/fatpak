// The map editor's reader and strings (mapread.h): MAPLOAD.MOD's and MAPIMG.MOD's.
#include "../../build/modules/sdk.h"
#include "mapread.h"
#include "text.h"

#define SRC MAP_CHK // the file being read
#define SRC_BLOCKS (MAP_READ_TABLES - MAP_CHK)

MapDoc doc;
char line[256];
unsigned char len, ended;
unsigned int crs, number;
static unsigned int read_block, read_off, read_eblock, read_eoff; // the reader's place in SRC; the end's

void Fail(unsigned int id) { // (ModMenu's lines, BOX_STRIDE apart: ModBox keeps only 19 characters in all)
  char* end = line;
  if (number) {
    ModString(PutNumber(ModString(line, S_PART(S_MAP_LINE_N, 0)), number), S_PART(S_MAP_LINE_N, 1));
    end += BOX_STRIDE;
  }
  ModString(end, id);
  ModMenu(line, number ? 2 : 1, 0xFF);
  while (!ModKey());
  ModAbort(0);
}

unsigned char MapLoad(const char* name, unsigned int size) {
  ModuleLoad load;
  load.block = SRC;
  load.blocks = SRC_BLOCKS;
  load.size = size;
  if (name && ModLoad(name, &load)) return 1;
  read_eblock = (unsigned int)(load.size >> 9);
  read_eoff = (unsigned int)load.size & 511;
  read_block = read_off = 0;
  number = crs = 0;
  return 0;
}

unsigned char MapReadLine(void) {
  unsigned char c;
  len = ended = 0;
  if (read_block == read_eblock && read_off == read_eoff) return 0;
  ++number;
  while (read_block != read_eblock || read_off != read_eoff) {
    Window(SRC + read_block);
    c = WINDOW[read_off];
    if (++read_off == 512) {
      read_off = 0;
      ++read_block;
    }
    if (c == '\n') {
      ended = 1;
      break;
    }
    if (len == 255) Fail(S_MAP_LONG_LINE);
    line[len++] = c;
  }
  if (len && line[len - 1] == '\r') {
    --len;
    ++crs;
  }
  line[len] = 0;
  return 1;
}

static void StrPut(unsigned int at, unsigned char b) {
  Window(MAP_STR + (at >> 9));
  WINDOW[at & 511] = b;
}

void MapHashClear(void) {
  unsigned int i;
  Window(MAP_HASH);
  for (i = 0; i < 512; ++i) WINDOW[i] = 0xFF;
}

unsigned int Intern(const char* s, unsigned char n) {
  unsigned char h = 0, i;
  unsigned int ref, head, at, bucket;
  for (i = 0; i < n; ++i) h = (unsigned char)((h << 1 | h >> 7) + (unsigned char)s[i]);
  bucket = (unsigned int)h << 1;
  Window(MAP_HASH);
  head = ref = WINDOW[bucket] | (unsigned int)WINDOW[bucket + 1] << 8;
  while (ref != NO_STRING) {
    for (i = 0; i < n && MapStrByte(ref + i) == (unsigned char)s[i]; ++i);
    if (i == n && !MapStrByte(ref + n)) return ref;
    ref = MapStrByte(ref - 2) | (unsigned int)MapStrByte(ref - 1) << 8;
  }
  at = doc.strings;
  if (at + n + 3 > MAP_STR_MAX) Fail(S_MAP_TOO_BIG);
  StrPut(at, (unsigned char)head);
  StrPut(at + 1, head >> 8);
  ref = at + 2;
  for (i = 0; i < n; ++i) StrPut(ref + i, s[i]);
  StrPut(ref + n, 0);
  doc.strings = ref + n + 1;
  Window(MAP_HASH);
  WINDOW[bucket] = (unsigned char)ref;
  WINDOW[bucket + 1] = ref >> 8;
  return ref;
}

unsigned char IsName(char c) {
  return c == '_' || (unsigned char)((c | 0x20) - 'a') < 26 || (unsigned char)(c - '0') < 10;
}

unsigned char Which(const char* list, const char* s, unsigned char n) {
  unsigned char k = 0, i;
  while (*list) {
    for (i = 0; i < n && list[i] == s[i]; ++i);
    if (i == n && !list[n]) return k;
    while (*list++);
    ++k;
  }
  return 0xFF;
}
