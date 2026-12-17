// PNGEXP: FILE > REBUILD (lib/pngdoc.h): the game's files from the image, as beisbolgb's img2rgbds.py writes
// them for a PNG in img/ or its players/, coaches/ or maps/ folder, byte for byte, beside it:
// - ui_font, simulation, baseball_fx, and anything under maps/: <name>.tiles (every cell, in order) and <name>.asm
//   (_<NAME>_TILE_COUNT, the Tiles INCBIN)
// - the rest: <name>.tiles (each different cell once, in the order they come), <name>.tilemap (a tile number a
//   cell; a _2x image's each tile * 4 + its quarter, two rows a row) and <name>.asm (TILE_COUNT, ROWS and
//   COLUMNS unless it's health_bar or a sprites image, an indexed image's Colors (each palette's two middle
//   colours, RGB / 8 rounded as Python does) and PaletteMap outside players/, the INCBINs)
// The INCBIN paths start at img/. Images in other folders share their folder's tileset (img2rgbds.py's folder
// sets), and SGB borders are converted for the SNES: those say to rebuild on a PC.
// A GIF (gif_to_asm, any folder under img/): <name>.tiles (each different cell of every frame once), a
// <name><frame>.tilemap a frame (_2x as a PNG's) and <name>.asm (TILE_COUNT, the Tiles INCBIN, each frame's
// ROWS, COLUMNS and TileMap INCBIN). One that isn't animated has none.
#include "lib/pngdoc.h"
#include "lib/stream.h"
#include "lib/text.h"

#define X_TILES PNG_SCRATCH // the tileset (up to 1024 tiles: 32 blocks)
#define X_HASH (PNG_SCRATCH + 32) // a byte a tile (2 blocks)
#define X_MAP (PNG_SCRATCH + 34) // a tile number a cell (2 blocks)
#define X_PAL (PNG_SCRATCH + 36) // a palette a cell (2 blocks)
#define BUFFER 256

static ModuleStream* st;
static unsigned char *buffer, result, doubled, tiles_only, has_map, colours;
static unsigned int fill, count, cells;
static unsigned int pixels[64];
static unsigned char tile[16], max_index;
static char name[40], upper[40], pascal[48], rel[160], tag[4]; // (tag: a GIF's frame number, else empty)
static unsigned char frame;

// --- Writing -------------------------------------------------------------------------------------

static void Flush(void) {
  if (fill && !result) {
    st->data = (const char*)buffer;
    st->count = fill;
    if (!(result = ModStream(STREAM_WRITE, st)) && st->done != fill) result = 0xFF; // the card's full
  }
  fill = 0;
}

static void Out(unsigned char b) {
  buffer[fill++] = b;
  if (fill == BUFFER) Flush();
}

static void Text(const char* t) { while (*t) Out(*t++); }

static void Number(unsigned int n) {
  char digits[8];
  *PutNumber(digits, n) = 0;
  Text(digits);
}

// dir/name<tag>.ext opened for writing (the path in the buffer, then the buffer emptied)
static void Open(const char* ext) {
  char* d = PutText((char*)buffer, m->dir);
  *d++ = '/';
  PutText(PutText(PutText(d, name), tag), ext)[0] = 0;
  st->data = (const char*)buffer;
  fill = 0;
  if (!result) result = ModStream(STREAM_REPLACE_OPEN, st);
}

static void Close(void) {
  unsigned char closed;
  Flush();
  closed = ModStream(STREAM_CLOSE, st);
  if (!result) result = closed;
}

// --- The rules -----------------------------------------------------------------------------------

static unsigned char Has(const char* text, const char* part) { // part somewhere in text
  unsigned char i;
  for (; *text; ++text) {
    for (i = 0; part[i] && text[i] == part[i]; ++i);
    if (!part[i]) return 1;
  }
  return 0;
}

static unsigned char Is(const char* a, const char* b) {
  while (*a && *a == *b) { ++a; ++b; }
  return *a == *b;
}

// name, upper, pascal, rel ("img/players/001Bubbi") from the context; 0 with the reason's string if it can't
static unsigned int Names(void) {
  const char *dir = m->dir, *img = 0, *folder = dir, *p;
  unsigned char i, k, c, cap = 1;
  for (i = 0; m->name[i] && i < sizeof(name) - 1; ++i) name[i] = m->name[i];
  name[i] = 0;
  for (k = i; k && name[k] != '.'; --k);
  if (name[k] == '.') name[k] = 0; // (".png")
  for (p = dir; *p; ++p)
    if (*p == '/') {
      folder = p + 1;
      if (p[1] == 'i' && p[2] == 'm' && p[3] == 'g' && (!p[4] || p[4] == '/')) img = p + 1;
    }
  if (!img) return S_PNG_NOT_IMG;
  if (png.type == PNG_GIF) {
    if (s.frames < 2) return S_PNG_STILL;
  }
  else if (!Is(folder, "img") && !Is(folder, "players") && !Is(folder, "coaches") && !Is(folder, "maps")) return S_PNG_FOLDER_SET;
  else if (Has(name, "sgb_border")) return S_PNG_FOLDER_SET;
  PutText(PutText(PutText(rel, img), "/"), name)[0] = 0;
  for (i = k = 0; (c = name[i]); ++i) { // PascalCase: _ joins words, each capitalised; these characters go
    upper[i] = c >= 'a' && c <= 'z' ? c - 32 : c;
    if (c == '_') { cap = 1; continue; }
    if (c != ' ' && c != '.' && c != '-' && c != '\'') pascal[k++] = cap && c >= 'a' && c <= 'z' ? c - 32 : c;
    cap = 0; // (a part's first character, even one that goes)
  }
  upper[i] = 0;
  pascal[k] = 0;
  doubled = Has(name, "_2x");
  tiles_only = png.type != PNG_GIF && (Is(name, "ui_font") || Is(name, "simulation") || Is(name, "baseball_fx") || Has(rel, "maps"));
  has_map = png.type == PNG_GIF || (!Is(name, "health_bar") && !Has(name, "sprites"));
  colours = png.type == PNG_INDEXED && !Has(rel, "players");
  return 0;
}

// --- The tiles -----------------------------------------------------------------------------------

// cell k's tile in the set (a new one at its end unless it's there, or every one with tiles_only): its number
static unsigned int Add(void) {
  unsigned char i, h = 0, *p;
  unsigned int t;
  for (i = 0; i < 16; ++i) h = (unsigned char)((h << 1 | h >> 7) ^ tile[i]);
  if (!tiles_only)
    for (t = 0; t < count; ++t) {
      if (*PngAt(X_HASH, t) != h) continue;
      p = PngAt(X_TILES, t << 4);
      for (i = 0; i < 16 && p[i] == tile[i]; ++i);
      if (i == 16) return t;
    }
  t = count++;
  *PngAt(X_HASH, t) = h;
  p = PngAt(X_TILES, t << 4);
  for (i = 0; i < 16; ++i) p[i] = tile[i];
  return t;
}

static unsigned char Tiles(void) { // 0 if there are over 256 (a GIF's frames together), or over X_MAP's 1024 cells
  unsigned char x, y, i, v, f;
  unsigned int k = 0, t;
  count = 0;
  max_index = 0;
  for (f = 0; f < s.frames || !f; ++f) {
  if (png.type == PNG_GIF) {
    s.rows_block = PNG_ROWS + PngTimes(f, s.frame_blocks);
  }
  for (y = 0; y < s.rows; ++y)
    for (x = 0; x < s.cols; ++x, ++k) {
      if (k == 1024) return 0;
      PngCell(x, y, pixels, 0);
      PngTile(pixels, tile);
      t = Add();
      *PngAt(X_MAP, k) = (unsigned char)t;
      *PngAt(X_PAL, k) = PngPalette(pixels);
      if (png.type == PNG_INDEXED)
        for (i = 0; i < 64; ++i) if ((v = (unsigned char)pixels[i]) > max_index) max_index = v;
    }
  }
  s.rows_block = PNG_ROWS + PngTimes(s.frame, s.frame_blocks);
  return count <= 256;
}

// --- The files -----------------------------------------------------------------------------------

static void Line(const char* a, const char* b, const char* c) { // a b c and a line end
  Text(a);
  Text(b);
  Text(c);
  Out('\n');
}

static void Def(const char* what, unsigned int n) { // DEF _NAME<tag>_<what> EQU n
  Text("DEF _");
  Text(upper);
  Text(tag);
  Text(what);
  Text(" EQU ");
  Number(n);
  Out('\n');
}

static void Rgb(unsigned char v) { // v / 8 rounded half to even (Python's round), right-aligned in 2
  unsigned char q = v >> 3, r = v & 7;
  if (r > 4 || (r == 4 && (q & 1))) ++q;
  if (q < 10) Out(' ');
  Number(q);
}

static void Colours(void) {
  unsigned char p, k, j, *e, palettes = (max_index >> 2) + 1;
  unsigned int index;
  Def("_PALETTE_COUNT", palettes);
  Line("_", pascal, "Colors:");
  for (p = 0; p < palettes; ++p)
    for (k = 2; k; --k) { // the palette's 2, then 1 (img2rgbds.py puts each before the last)
      index = (unsigned int)(p << 2) + k;
      Text("  RGB ");
      for (j = 0; j < 3; ++j) {
        e = PngAt(PNG_PLTE, index + (index << 1) + j);
        Rgb(index < png.palette ? *e : 0);
        if (j < 2) Text(", ");
      }
      Out('\n');
    }
  Line("_", pascal, "PaletteMap:");
  for (index = 0, p = 0; p < s.rows; ++p) {
    Text("  DB ");
    for (k = 0; k < s.cols; ++k, ++index) {
      if (k) Out(',');
      Out('0' + *PngAt(X_PAL, index));
    }
    Out('\n');
  }
}

static void Tag(void) { PutNumber(tag, frame)[0] = 0; } // a GIF's frame's number after the names

static void Asm(void) {
  Open(".asm");
  Text("IF !DEF(_");
  Text(upper);
  Text("_TILE_COUNT)\n");
  Def("_TILE_COUNT", (tiles_only || doubled) && png.type != PNG_GIF ? cells : count);
  if (!tiles_only && png.type != PNG_GIF) {
    if (has_map) {
      Def("_ROWS", (unsigned int)s.rows << doubled);
      Def("_COLUMNS", (unsigned int)s.cols << doubled);
    }
    if (colours) Colours();
  }
  Text("_");
  Text(pascal);
  Text("Tiles: INCBIN \"");
  Line(rel, ".tiles", "\"");
  for (frame = 0; frame < s.frames || !frame; ++frame) { // (a GIF's frames, else once)
    if (png.type == PNG_GIF) {
      Tag();
      Def("_ROWS", (unsigned int)s.rows << doubled);
      Def("_COLUMNS", (unsigned int)s.cols << doubled);
    }
    if (!tiles_only && has_map) {
      Text("_");
      Text(pascal);
      Text(tag);
      Text("TileMap: INCBIN \"");
      Line(rel, tag, ".tilemap\"");
    }
  }
  tag[0] = 0;
  Text("ENDC\n");
  Close();
}

static void TileFile(void) {
  unsigned int t;
  unsigned char i;
  Open(".tiles");
  for (t = 0; t < count; ++t)
    for (i = 0; i < 16; ++i) Out(*PngAt(X_TILES, (t << 4) + i));
  Close();
}

static void MapFile(unsigned int base) { // (base: the frame's first cell in X_MAP)
  unsigned char y, x, half, quarter;
  unsigned int k;
  Open(".tilemap");
  for (y = 0; y < s.rows; ++y)
    for (half = 0; half <= doubled; ++half)
      for (x = 0, k = base + PngCellIndex(0, y); x < s.cols; ++x, ++k)
        if (!doubled) Out(*PngAt(X_MAP, k));
        else for (quarter = 0; quarter < 2; ++quarter) Out((*PngAt(X_MAP, k) << 2) + (half << 1) + quarter);
  Close();
}

unsigned char ModuleMain(MapContext* context) {
  ModuleStream* scratch;
  unsigned int why, base;
  PngBegin(context);
  m->state = MAP_RESUME;
  if (s.magic != PNG_MAGIC) return PngView();
  ModStream(STREAM_SCRATCH, &scratch); // (the handle and data in the host's scratch: WRAM)
  st = scratch;
  buffer = (unsigned char*)(st + 1);
  result = 0;
  cells = PngTimes(s.rows, s.cols);
  if ((why = Names())) {
    ModBox(Str(why));
    while (!ModKey());
    ModHideBox();
    return PngView();
  }
  ModBox(Str(S_PNG_REBUILDING));
  if (!Tiles()) {
    ModHideBox();
    ModBox(Str(S_PNG_MANY_TILES));
    while (!ModKey());
    ModHideBox();
    return PngView();
  }
  TileFile();
  if (png.type == PNG_GIF)
    for (frame = 0, base = 0; frame < s.frames; ++frame, base += cells) {
      Tag();
      MapFile(base);
    }
  else if (!tiles_only && has_map) MapFile(0);
  tag[0] = 0;
  Asm();
  ModHideBox();
  ModBox(Str(result == 0xFF ? S_DISK_FULL : result ? S_SD_ERROR : S_PNG_REBUILT));
  while (!ModKey());
  ModHideBox();
  return PngView();
}
