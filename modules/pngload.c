// PNGLOAD: reads the PNG the browser opened (pngdoc.h) into PSRAM: the file whole (ModLoad, from the map's
// folder, which the host makes module_dir), its rows inflated and unfiltered (lib/png.c, GIT.MOD's inflater),
// the cells' tiles (each different tile once, up to 256), their palettes, the GBC colours from PLTE (four a
// palette, colour 0 the lightest: index palette * 4 + 3) or greys, and the chunks the save keeps. Run first for
// a .png (MAP_NEW) and for REVERT; returns MAP_RUN for the cell view, or 0 after a box saying why it can't. Rows
// over PNG_ROWS (256x256 RGBA) go to ADD_BLOCK, which an open large file uses: then it can't.
#include "lib/pngdoc.h"
#include "lib/text.h"

GitInflateTables git_inflate_tables;
static unsigned int file_at, file_size;
static GitU32 rows_at;
static unsigned char idat; // the rows have started: chunks from now on come after IDAT
#define PART 512 // the rows are unfiltered in parts this long, each with the 4 bytes before it (the left pixel)
static unsigned char rows_buffer[2 * (4 + PART)]; // two parts' (Unfilter), or a row's pixels (Cells: up to 1024)
#define row_a rows_buffer
#define row_b (rows_buffer + 4 + PART)
#define PNG_LARGE_OPEN 6 // (a reason to stop: rows that need ADD_BLOCK while a large file is open)
// the cell row's tiles as they're built, and each tile's hash (to find a match quickly): in the inflater's
// tables, done with by then
#define band ((unsigned char*)&git_inflate_tables)
static unsigned char hashes[256], counts[32 * 8]; // a cell's palettes counted, 8 a cell
static unsigned char seen; // greys found, a bit a shade

static void Progress(void) { ModProgress(Str(S_PNG_READING)); } // (drawn after 5 seconds, then every 5)

// --- The file ------------------------------------------------------------------------------------

unsigned char PngIn(void) {
  if (file_at >= file_size) {
    png_error = PNG_TRUNCATED;
    return 0;
  }
  return *PngAt(PNG_FILE, file_at++);
}

static unsigned char* Rows(GitU32 at) {
  Window(s.rows_block + (unsigned int)(at >> 9));
  return WINDOW + ((unsigned int)at & 511);
}

void GitOutByte(unsigned char byte) {
  if (!idat) { // the rows' first byte: where they fit
    idat = 1;
    s.rows_block = PNG_ROWS;
    if (png.size > (GitU32)PNG_ROWS_BLOCKS << 9) {
      if (*(const unsigned char*)ModStat(MODULE_STAT_LARGE)) png_error = git_inflate_error = PNG_LARGE_OPEN;
      s.rows_block = ADD_BLOCK; // (up to 256 x 1025 bytes)
    }
  }
  if (rows_at >= png.size || png_error) {
    if (!png_error) png_error = git_inflate_error = PNG_TOO_BIG;
    return;
  }
  *Rows(rows_at++) = byte;
  if (!(unsigned char)rows_at && !((unsigned char)(rows_at >> 8) & 15)) Progress(); // every 4 KiB
}

unsigned char GitOutBack(unsigned int distance) { return *Rows(rows_at - distance); }

// a chunk kept for saving (every one but IHDR, IDAT, IEND and tIME, which would be wrong); PLTE's colours copied
unsigned char PngOther(const unsigned char* type, GitU16 length) {
  unsigned char* e;
  GitU32 at = png_offset - 8, n = (GitU32)length + 12;
  unsigned int i;
  unsigned char b;
  if (type[0] == 't' && type[1] == 'I' && type[2] == 'M' && type[3] == 'E') return 0;
  if (s.chunks == PNG_CHUNK_MAX) return PNG_UNSUPPORTED;
  if (!idat) s.after = s.chunks + 1;
  e = PngAt(PNG_CHUNKS, (unsigned int)s.chunks++ << 2);
  e[0] = (unsigned char)at; // (the file's under 64 KiB)
  e[1] = (unsigned char)(at >> 8);
  e[2] = (unsigned char)n;
  e[3] = (unsigned char)(n >> 8);
  if (type[0] == 'P' && type[1] == 'L') for (i = 0; i < length; ++i) {
    b = PngByte(); // (first: it moves the window to the file)
    *PngAt(PNG_PLTE, i) = b;
  }
  return 0;
}

// --- Rows ----------------------------------------------------------------------------------------

// n bytes at the rows' offset at into buffer, or (write) back
static void RowCopy(GitU32 at, unsigned char* buffer, unsigned int n, unsigned char write) {
  unsigned int off, take;
  unsigned char* p;
  while (n) {
    off = (unsigned int)at & 511;
    take = 512 - off;
    if (take > n) take = n;
    p = Rows(at);
    at += take;
    n -= take;
    if (write) while (take--) *p++ = *buffer++;
    else while (take--) *buffer++ = *p++;
  }
}

static unsigned char Unfilter(void) {
  unsigned int y, x, k, n = png.stride + 1, i;
  unsigned char filter, result, zero = 0;
  GitU32 at = 0;
  for (y = 0; y < png.height; ++y, at += n) {
    RowCopy(at, &filter, 1, 0);
    RowCopy(at, &zero, 1, 1); // (unfiltered: filter 0)
    for (i = 0; i < 4; ++i) row_a[i] = row_b[i] = 0;
    for (x = 0; x < png.stride; x += k) {
      k = png.stride - x;
      if (k > PART) k = PART;
      RowCopy(at + 1 + x, row_a + 4, k, 0);
      if (y) RowCopy(at + 1 + x - n, row_b + 4, k, 0);
      else for (i = 0; i < k; ++i) row_b[4 + i] = 0;
      if ((result = PngUnfilter(filter, row_a + 4, row_b + 4, k))) return result;
      RowCopy(at + 1 + x, row_a + 4, k, 1);
      for (i = 0; i < 4; ++i) { // the part's last pixel: the next one's left (k is PART if there's one)
        row_a[i] = row_a[PART + i];
        row_b[i] = row_b[PART + i];
      }
    }
  }
  return 0;
}

// --- Cells ---------------------------------------------------------------------------------------

// the band's cell cx's tile: a matching one's number, else a new one's (256: too many)
static unsigned int Match(unsigned char cx) {
  unsigned char *tile = band + ((unsigned int)cx << 4), *p, i, h = 0;
  unsigned int t;
  for (i = 0; i < 16; ++i) h = (unsigned char)((h << 1 | h >> 7) ^ tile[i]);
  for (t = 0; t < s.tiles; ++t) {
    if (hashes[t] != h) continue;
    p = PngAt(PNG_TILES, t << 4);
    for (i = 0; i < 16 && p[i] == tile[i]; ++i);
    if (i == 16) return t;
  }
  if (t == 256) return t;
  hashes[t] = h;
  p = PngAt(PNG_TILES, t << 4);
  for (i = 0; i < 16; ++i) p[i] = tile[i];
  ++s.tiles;
  return t;
}

// the tiles and palettes of every cell, a row of cells at a time; 0 if there are too many tiles
static unsigned char Cells(void) {
  unsigned char cy, cx, j, x, v, best, *c;
  unsigned int k = 0, n = png.stride + 1, t;
  GitU32 at = 1;
  for (cy = 0; cy < s.rows; ++cy) {
    Progress();
    for (x = 0; x < 255; ++x) counts[x] = 0;
    counts[255] = 0;
    for (j = 0; j < 8; ++j, at += n) {
      RowCopy(at, row_a, png.stride, 0);
      for (cx = 0; cx < s.cols; ++cx) {
        PngTileLine(row_a, (unsigned int)cx << 3, band + ((unsigned int)cx << 4) + (j << 1));
        for (x = 0; x < 8; ++x) {
          v = PngSample(row_a, ((unsigned int)cx << 3) + x);
          if (png.type == PNG_INDEXED) ++counts[(cx << 3) + ((v >> 2) & 7)];
          else if (!(seen & (1 << (v >> 6)))) {
            seen |= 1 << (v >> 6);
            s.greys[v >> 6] = v;
          }
        }
      }
    }
    for (cx = 0; cx < s.cols; ++cx, ++k) {
      if ((t = Match(cx)) == 256) return 0;
      *PngAt(PNG_MAP, k) = (unsigned char)t;
      c = counts + (cx << 3);
      for (best = 0, j = 1; j < 8; ++j) if (c[j] > c[best]) best = j;
      *PngAt(PNG_ATTR, k) = best;
    }
  }
  return 1;
}

// the GBC palettes: PLTE's, colour c of palette p being index p * 4 + 3 - c (greys past it or without it)
static void Colours(void) {
  static const unsigned char levels[4] = {31, 21, 10, 0}; // white, light, dark, black
  unsigned char p, c, *e, i;
  unsigned int bgr, index;
  for (p = 0; p < 8; ++p)
    for (c = 0; c < 4; ++c) {
      index = (unsigned int)p << 2 | (3 - c);
      if (png.type == PNG_INDEXED && index < png.palette) {
        e = PngAt(PNG_PLTE, index + (index << 1));
        bgr = e[0] >> 3 | (unsigned int)(e[1] >> 3) << 5 | (unsigned int)(e[2] >> 3) << 10;
      }
      else {
        i = levels[c];
        bgr = i | (unsigned int)i << 5 | (unsigned int)i << 10;
      }
      s.colors[(p << 3) + (c << 1)] = (unsigned char)bgr;
      s.colors[(p << 3) + (c << 1) + 1] = bgr >> 8;
    }
}

// why it can't (a wide module can't wait for a key: PNGVIEW.MOD says it, then closes the editor)
static unsigned char Report(unsigned int id) {
  s.magic = 0;
  s.error = id;
  m->state = MAP_RESUME;
  PngKeep();
  m->run = MAP_PNG_VIEW;
  return MAP_RUN;
}


unsigned char ModuleMain(MapContext* context) {
  ModuleLoad load;
  unsigned char result, i, *p;
  PngBegin(context);
  m->leave = 0; // (the browser's context isn't cleared: MAPLOAD.MOD's too)
  load.block = PNG_FILE;
  load.blocks = PNG_FILE_BLOCKS;
  if ((result = ModLoad(m->name, &load))) return Report(load.size > (GitU32)PNG_FILE_BLOCKS << 9 ? S_PNG_TOO_BIG : S_PNG_UNREADABLE);
  Progress();
  file_size = (unsigned int)load.size;
  file_at = 0;
  rows_at = 0;
  idat = seen = 0;
  for (p = (unsigned char*)&s, i = 0; i < sizeof(s); ++i) p[i] = 0;
  result = PngDecode();
  if (!result) result = Unfilter();
  if (result) return Report(result == PNG_UNSUPPORTED ? S_PNG_UNSUPPORTED : result == PNG_TOO_BIG ? S_PNG_TOO_BIG :
                            result == PNG_LARGE_OPEN ? S_PNG_LARGE : S_PNG_UNREADABLE);
  if ((png.width & 7) || (png.height & 7)) return Report(S_PNG_NOT_CELLS);
  PngCopy(&s.info, &png, sizeof(png));
  s.cols = png.width >> 3;
  s.rows = png.height >> 3;
  s.rows_size = png.size;
  for (i = 0; i < 4; ++i) s.greys[i] = i << 6 | i << 4 | i << 2 | i; // (0, 85, 170, 255 unless the image has its own)
  if (!Cells()) return Report(S_PNG_MANY_TILES);
  Colours();
  *PngAt(PNG_COLOURS, 0) = 1; // (no colours read yet)
  s.magic = PNG_MAGIC;
  s.tool = PNG_PENCIL;
  s.color = 3;
  s.view = PNG_CELL_TOOLS;
  m->dirty = 0;
  m->state = MAP_RESUME;
  PngKeep();
  return PngView();
}
