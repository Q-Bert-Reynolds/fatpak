// PNGLOAD: reads the PNG the browser opened (pngdoc.h) into PSRAM: the file whole (ModLoad, from the map's
// folder, which the host makes module_dir), its rows inflated and unfiltered (lib/png.c, GIT.MOD's inflater),
// the cells' tiles (each different tile once, up to 256), their palettes, the GBC colours from PLTE (four a
// palette, colour 0 the lightest: index palette * 4 + 3) or greys, and the chunks the save keeps. Run first for
// a .png (MAP_NEW) and for REVERT; returns MAP_RUN for the cell view, or 0 after a box saying why it can't. Rows
// over PNG_ROWS (256x256 RGBA) go to ADD_BLOCK, which an open large file uses: then it can't. A GIF (lib/gifread.c):
// its frames' indices, frame 0 shown, the inks painting uses. Run by PNGDO.MOD with PNG_DO_PALETTE for a GIF's
// next frame: its tiles (over 256: the frame before again, s.error says why), then PNGDO's way back.
#include "lib/pngscan.h"
#include "lib/gifread.h"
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
// the cell row's tiles as they're built (lib/pngscan.c's band): in the inflater's tables, done with by then
#define band ((unsigned char*)&git_inflate_tables)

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

static unsigned char Unfilter(void) {
  unsigned int y, x, k, n = png.stride + 1, i;
  unsigned char filter, result, zero = 0;
  GitU32 at = 0;
  for (y = 0; y < png.height; ++y, at += n) {
    PngRowCopy(at, &filter, 1, 0);
    PngRowCopy(at, &zero, 1, 1); // (unfiltered: filter 0)
    for (i = 0; i < 4; ++i) row_a[i] = row_b[i] = 0;
    for (x = 0; x < png.stride; x += k) {
      k = png.stride - x;
      if (k > PART) k = PART;
      PngRowCopy(at + 1 + x, row_a + 4, k, 0);
      if (y) PngRowCopy(at + 1 + x - n, row_b + 4, k, 0);
      else for (i = 0; i < k; ++i) row_b[4 + i] = 0;
      if ((result = PngUnfilter(filter, row_a + 4, row_b + 4, k))) return result;
      PngRowCopy(at + 1 + x, row_a + 4, k, 1);
      for (i = 0; i < 4; ++i) { // the part's last pixel: the next one's left (k is PART if there's one)
        row_a[i] = row_a[PART + i];
        row_b[i] = row_b[PART + i];
      }
    }
  }
  return 0;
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


static unsigned char ShowFrame(unsigned char frame) { // a GIF's frame's tiles; 0 if it has over 256
  s.frame = frame;
  s.rows_block = PNG_ROWS + PngTimes(frame, s.frame_blocks);
  png_band = band;
  png_row = rows_buffer;
  png_seen = 15; // (the greys are the inks')
  return PngCells();
}

static unsigned char NextFrame(void) {
  unsigned char was = s.frame;
  s.request = 0;
  s.undos = s.redos = 0; // (undo's steps are the frame's cells)
  if (!ShowFrame(was + 1 == s.frames ? 0 : was + 1)) {
    ShowFrame(was);
    s.error = S_PNG_MANY_TILES; // (PNGVIEW.MOD says it; the image stays open)
    s.panel = 0;
  }
  if (s.panel) { // (as PNGDO.MOD comes back)
    s.panel = 0;
    s.request = PNG_ASK_PANEL;
    PngKeep();
    m->run = MAP_PNG_TOOL;
    return MAP_RUN;
  }
  PngKeep();
  return PngView();
}

unsigned char ModuleMain(MapContext* context) {
  ModuleLoad load;
  unsigned char result, i, *p;
  PngBegin(context);
  if (s.magic == PNG_MAGIC && s.request == PNG_DO_PALETTE) return NextFrame();
  m->leave = 0; // (the browser's context isn't cleared: MAPLOAD.MOD's too)
  load.block = PNG_FILE;
  load.blocks = PNG_FILE_BLOCKS;
  if ((result = ModLoad(m->name, &load))) return Report(load.size > (GitU32)PNG_FILE_BLOCKS << 9 ? S_PNG_TOO_BIG : S_PNG_UNREADABLE);
  Progress();
  file_size = (unsigned int)load.size;
  file_at = 0;
  rows_at = 0;
  idat = png_seen = 0;
  for (p = (unsigned char*)&s, i = 0; i < sizeof(s); ++i) p[i] = 0;
  png_band = band;
  png_row = rows_buffer;
  gif_stack = rows_buffer;
  if (*PngAt(PNG_FILE, 0) == 'G') result = GifRead(); // (a GIF: "GIF87a", "GIF89a")
  else {
    result = PngDecode();
    if (!result) result = Unfilter();
  }
  if (result) return Report(result == PNG_UNSUPPORTED ? S_PNG_UNSUPPORTED : result == PNG_TOO_BIG ? S_PNG_TOO_BIG :
                            result == PNG_LARGE_OPEN ? S_PNG_LARGE : S_PNG_UNREADABLE);
  if ((png.width & 7) || (png.height & 7)) return Report(S_PNG_NOT_CELLS);
  PngCopy(&s.info, &png, sizeof(png));
  s.cols = png.width >> 3;
  s.rows = png.height >> 3;
  s.rows_size = png.size;
  for (i = 0; i < 4; ++i) s.greys[i] = i << 6 | i << 4 | i << 2 | i; // (0, 85, 170, 255 unless the image has its own)
  if (!PngCells()) return Report(S_PNG_MANY_TILES);
  if (png.type == PNG_GIF) GifInks();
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
