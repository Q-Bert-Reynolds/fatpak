// TMAPVIEW: a Beisbol .tilemap (img2rgbds.py's: a tile number a byte, row by row) viewed and edited with
// what its .asm says: the size (DEF _<NAME>_ROWS and _COLUMNS), the tiles (the "Tiles: INCBIN" file, from
// this folder), and the GBC colours (_<Name>Colors: two RGB middle colours a palette, white and black around
// them as the game's GBCSetTwoColorBGPalettes loads them; _<Name>PaletteMap: a palette a cell). The .asm is
// <name>.asm, or a folder's set's <folder>.asm (demo_, home_ and away_ dropped), from the tilemap's folder.
// A _2x image's entries are tile * 4 + its quarter (bit 0 the right half, bit 1 the bottom), drawn from the
// tile doubled; its palette map is the image's before doubling.
//
// The screen is the BG map itself (ModBackground, as MAPVIEW's): the tiles at their numbers ($8800 mode; GBC:
// 0-127 in VRAM bank 1, as MAPVIEW's font, since the host's text uses bank 0 there),
// the map at the BG map's top left, the rest a dotted backdrop; a map smaller than the view is centred.
// GBC: the image's palettes (greys without any); DMG and an SGB at 160x144: greys.
//
// Editing (lib/tmap.h, TMAPTOOL.MOD the rest): a cursor sprite on a cell, which the d-pad moves (four cells with B
// held), the view gliding after it to keep it centred. A uses A's tool: the pencil puts the panel's tile in the
// cell (held while moving: in each cell on the way, one undo step), the fill in the cells around it of its tile,
// the picker takes the cell's tile, then the pencil again. Select: the tool panel (TMAPTOOL); Ctrl+Z, Ctrl+Y.
// SGB fullscreen views only: the SNES's map the same way (its tiles, cells and colours), rows drawn as they come
// into view, the d-pad scrolling a pixel a frame (four with B held).
//
// Start (or Escape): the host's menu (FILE > SAVE: TMAPTOOL).
#include "lib/tmap.h"
#include "lib/text.h"

#define SNES_CELLS 4 // ModBackground's in SGB fullscreen (src/sgb/display.asm's FsBackground): a row of cells
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours
#define SGB_COLS 33 // the SNES's view: 256x224, a cell more each way
#define SGB_ROWS 29

#define WHITE (29 | 29 << 5 | 27 << 10) // Beisbol's COLOR_OFF_WHITE
#define WALK 1
#define RUN 4

static char line[96], upper[40], tiles_name[40], text[48];
static unsigned char lp, view_rows, state, stroke;
static unsigned long pos, size;
static unsigned int pals; // the palette map's entries so far
static unsigned int max_x, max_y; // the camera's limit (a map smaller than the view: its centred place)
static unsigned int tail; // the fill's queue

static const unsigned char twice[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};
static const unsigned char ring[16] = { // the cursor sprite: a ring of colour 3, one of colour 1 inside it, clear within
  0xFF, 0xFF, 0xFF, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xFF, 0x81, 0xFF, 0xFF};

// --- The .asm ------------------------------------------------------------------------------------

static unsigned char ReadLine(void) {
  unsigned char n = 0, c, comment = 0;
  if (pos >= size) return 0;
  while (pos < size) {
    c = *At(ASM_BLOCK, (unsigned int)pos++);
    if (c == '\n') break;
    if (c == ';') comment = 1;
    if (!comment && c != '\r' && n < sizeof(line) - 1) line[n++] = c;
  }
  line[n] = 0;
  lp = 0;
  return 1;
}
static void Space(void) { while (line[lp] == ' ' || line[lp] == '\t' || line[lp] == ',') ++lp; }
static unsigned char Number(void) {
  unsigned char n = 0;
  Space();
  while (line[lp] >= '0' && line[lp] <= '9') n = (n << 3) + (n << 1) + (line[lp++] - '0');
  return n;
}
// s at lp (then past it): 1 if it's there
static unsigned char Word(const char* s) {
  unsigned char i = 0;
  while (s[i] && line[lp + i] == s[i]) ++i;
  if (s[i]) return 0;
  lp += i;
  return 1;
}
// the line has s somewhere (lp just past it)
static unsigned char Has(const char* s) {
  for (lp = 0; line[lp]; ++lp) {
    unsigned char k = lp;
    if (Word(s)) return 1;
    lp = k;
  }
  return 0;
}

#define L_NONE 0 // what the lines after a label are
#define L_COLORS 1
#define L_PALS 2

// the .asm in PSRAM: rows, cols, the tiles' name, colours and the palette map
static void Read(void) {
  unsigned char i, n;
  pos = 0;
  while (ReadLine()) {
    lp = 0;
    Space();
    if (Word("DEF _")) { // DEF _NAME_ROWS EQU 7
      if (!Word(upper) || line[lp] != '_') continue;
      ++lp;
      i = Word("ROWS") ? 1 : Word("COLUMNS") ? 2 : 0;
      if (!i || !Has(" EQU")) continue;
      n = Number();
      if (i == 1) s.rows = n;
      else s.cols = n;
      continue;
    }
    if (Has("Tiles: INCBIN \"")) { // the tiles' file name, past its folders
      for (i = 0; line[lp] && line[lp] != '"'; ++lp) {
        if (line[lp] == '/') i = 0;
        else if (i < sizeof(tiles_name) - 1) tiles_name[i++] = line[lp];
      }
      tiles_name[i] = 0;
      state = L_NONE;
      continue;
    }
    if (Has("Colors:")) { state = L_COLORS; continue; }
    if (Has("PaletteMap:")) { state = L_PALS; continue; }
    lp = 0;
    Space();
    if (state == L_COLORS && Word("RGB")) { // a palette's middle colours, 1 then 2
      unsigned char* c;
      unsigned int bgr;
      if (s.palettes == 16) continue;
      c = s.colors + ((s.palettes >> 1) << 3) + 2 + ((s.palettes & 1) << 1);
      bgr = Number();
      bgr |= (unsigned int)Number() << 5;
      bgr |= (unsigned int)Number() << 10;
      c[0] = (unsigned char)bgr;
      c[1] = bgr >> 8;
      ++s.palettes;
      continue;
    }
    if (state == L_PALS && Word("DB")) {
      while (1) {
        Space();
        if (line[lp] < '0' || line[lp] > '9') break;
        n = Number();
        if (pals < 1024) *At(PAL, pals++) = n & 7;
      }
      continue;
    }
    if (line[0] && line[0] != ' ' && line[0] != '\t') state = L_NONE; // another label
  }
}

static unsigned char Load(const char* name, unsigned short block, unsigned char blocks) {
  ModuleLoad load;
  load.block = block;
  load.blocks = blocks;
  if (ModLoad(name, &load)) return 0;
  size = load.size;
  return 1;
}
// the .asm read: <name>.asm, else the folder's set's <folder>.asm (demo_, home_, away_ dropped); 1 if it gave
// a size. upper: the name in capitals ("CALVIN_BACK_2X"), doubled: a _2x image's
static unsigned char FindAsm(void) {
  const char *name = v->name, *dir = v->dir, *folder = dir;
  unsigned char i, k;
  for (i = 0; name[i] && name[i] != '.' && i < sizeof(upper) - 1; ++i) {
    k = name[i];
    upper[i] = k >= 'a' && k <= 'z' ? k - 32 : k;
    text[i] = k;
  }
  upper[i] = 0;
  s.doubled = i > 3 && upper[i - 3] == '_' && upper[i - 2] == '2' && upper[i - 1] == 'X';
  PutText(text + i, ".asm")[0] = 0;
  if (Load(text, ASM_BLOCK, ASM_BLOCKS)) {
    Read();
    if (s.rows && s.cols) return 1;
  }
  for (i = 0; dir[i]; ++i) if (dir[i] == '/') folder = dir + i + 1;
  for (k = 0; k < 3; ++k) { // (one of them, at the start)
    const char* drop = k == 0 ? "demo_" : k == 1 ? "home_" : "away_";
    for (i = 0; drop[i] && folder[i] == drop[i]; ++i);
    if (!drop[i]) { folder += i; break; }
  }
  PutText(PutText(text, folder), ".asm")[0] = 0;
  if (!Load(text, ASM_BLOCK, ASM_BLOCKS)) return 0;
  Read();
  return s.rows && s.cols;
}

// --- The tiles -----------------------------------------------------------------------------------

// OUT: the tiles as the map uses them (a _2x image's: each tile's quarters doubled, 4 a tile), the backdrop
static void Tiles(void) {
  unsigned char t[16], o[16], i, q, *p;
  unsigned int k;
  for (k = 0; k < 256; ++k) {
    if (s.doubled) {
      if (!(k & 3)) { p = At(TIL, (k >> 2) << 4); for (i = 0; i < 16; ++i) t[i] = p[i]; }
      q = k & 3;
      for (i = 0; i < 8; ++i) { // line i: the source's line (q's half) i / 2, its half's 4 pixels twice
        unsigned char l = ((q & 2) << 1) + (i >> 1), lo = t[l << 1], hi = t[(l << 1) + 1];
        if (!(q & 1)) { lo >>= 4; hi >>= 4; }
        o[i << 1] = twice[lo & 15];
        o[(i << 1) + 1] = twice[hi & 15];
      }
    }
    else { p = At(TIL, k << 4); for (i = 0; i < 16; ++i) o[i] = p[i]; }
    if (k == BACKDROP) for (i = 0; i < 16; ++i) o[i] = i & 2 ? 0 : i & 1 ? 0 : (i & 4 ? 0x22 : 0x88);
    p = At(OUT, k << 4);
    for (i = 0; i < 16; ++i) p[i] = o[i];
  }
}

// --- The screen ----------------------------------------------------------------------------------

#ifdef HOST_TEST
void LoadPalettes(const unsigned char* colors);
#else
static void LoadPalettes(const unsigned char* colors) __naked { // the 8 BG palettes, 64 bytes
  colors;
  __asm
	ld	h, d
	ld	l, e
	ld	a, $80
	ldh	[$FF68], a ;// BCPS: palette 0, auto increment
	ld	c, 64
.colour:
	di
.wait:
	ldh	a, [$FF41]
	and	a, 2
	jr	nz, .wait
	ld	a, [hl+]
	ldh	[$FF69], a
	ei
	dec	c
	jr	nz, .colour
	ret
  __endasm;
}
#endif

// SGB fullscreen: the SNES map's row for the map's row y, its 33 cells from the view's left
static void SnesRow(int y) {
  int x = s.cam_x >> 3, end = x + SGB_COLS;
  ModBackground(SNES_CELLS, (unsigned int)((unsigned char)x & 63) << 8 | ((unsigned char)y & 31));
  for (; x != end; ++x) ModBackground(SNES_CELL, Cell(x, y));
}

static void Footer(void) {
  char* end = PutNumber(text, s.cols);
  *end++ = 'x';
  end = PutNumber(end, s.rows);
  *end++ = ' ';
  end = PutNumber(end, s.tiles);
  end = PutText(end, Str(S_TMAP_TILES));
  if (s.palettes) {
    *end++ = ' ';
    end = PutNumber(end, (s.palettes + 1) >> 1);
    end = PutText(end, Str(S_TMAP_PALETTES));
  }
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// everything on screen: tiles, colours, cells, the cursor's tile
static void Show(void) {
  unsigned int t;
  unsigned char i;
  int r;
  ModDraw(); // the host's rows, then a frame or two for a box's rows to go back
  ModFrame();
  ModFrame();
  Background(1);
  if (sgb) {
    for (i = 0; i < 8; ++i) {
      Window(OUT + i);
      ModBackground(SNES_TILES, i << 5);
    }
    ModBackground(SNES_COLORS, (unsigned int)s.colors);
    for (r = (s.cam_y - 8) >> 3, i = 0; i < SGB_ROWS; ++i, ++r) SnesRow(r);
    Background(1);
    return;
  }
  for (t = 0; t < 256; ++t) { // GBC: 0-127 in bank 1 (the host's text uses bank 0's $9000, as MAPVIEW found)
    if (gbc) VBK = t < 128;
    VTile((unsigned char*)(t < 128 ? 0x9000 + (t << 4) : 0x8000 + (t << 4)), At(OUT, t << 4));
  }
  VBK = gbc; // the cursor's tile ($8000 mode, as sprites are: GBC bank 1)
  VTile((unsigned char*)0x8000 + (CURSOR_TILE << 4), ring);
  VBK = 0;
  if (gbc) LoadPalettes(s.colors);
  else BGP = 0xE4;
  Cells();
}

// the view's range: a map smaller than it centred, else 0 to the map less the view
static void Range(unsigned int map, unsigned int view, int* at, unsigned int* max) {
  if (map <= view) *at = (int)(*max = (unsigned int)-(int)((view - map) >> 1));
  else {
    *max = map - view;
    if (*at < 0 || *at > (int)*max) *at = 0;
  }
}

// a message box until a key; closes the viewer
static unsigned char Report(unsigned int id) {
  ModBox(Str(id));
  while (!ModKey());
  ModHideBox();
  return 0;
}

// --- Editing -------------------------------------------------------------------------------------

static unsigned char* Entry(unsigned char x, unsigned char y) { return At(MAP, Times(y, s.cols) + x); }

// the fill's: a cell given the tile, then looked around
static void Mark(unsigned char x, unsigned char y) {
  unsigned char* q;
  *Entry(x, y) = s.tile;
  q = At(QUEUE, tail << 1);
  q[0] = x;
  q[1] = y;
  ++tail;
}

// the cells of tile old joined to the cursor's (and it) given the pencil's tile, each once (it isn't old)
static void Fill(unsigned char old) {
  unsigned int head = 0;
  unsigned char x, y, *q;
  tail = 0;
  Mark(s.x, s.y);
  while (head != tail) {
    q = At(QUEUE, head++ << 1);
    x = q[0];
    y = q[1];
    if (x && *Entry(x - 1, y) == old) Mark(x - 1, y);
    if (x + 1 < s.cols && *Entry(x + 1, y) == old) Mark(x + 1, y);
    if (y && *Entry(x, y - 1) == old) Mark(x, y - 1);
    if (y + 1 < s.rows && *Entry(x, y + 1) == old) Mark(x, y + 1);
  }
  Cells();
}

// A's tool at the cursor: an undo step first, unless the stroke has one
static void Use(void) {
  unsigned char t = *Entry(s.x, s.y);
  if (s.tool == B_PICKER) {
    s.tile = t;
    s.tool = B_PENCIL;
    return;
  }
  if (t == s.tile) return;
  if (!stroke) Push();
  stroke = 1;
  if (s.tool == B_FILL) Fill(t);
  else {
    *Entry(s.x, s.y) = s.tile;
    PutCell(s.x, s.y);
  }
}

// the camera's goal on one axis: cell c centred, within 0 to max (a map smaller than the view: its place)
static int Goal(unsigned char c, unsigned int max, unsigned char half) {
  int g;
  if ((int)max <= 0) return (int)max;
  g = ((int)c << 3) + 4 - half;
  return g < 0 ? 0 : g > (int)max ? (int)max : g;
}

// a quarter of the way there, at least a pixel
static int Glide(int at, int goal) {
  int d = goal - at;
  return at + (d > 0 ? (d + 3) >> 2 : -((3 - d) >> 2));
}

// the cursor sprite on its cell, hidden off the view (the camera still on its way)
static void Cursor(void) {
  int y = ((int)s.y << 3) - s.cam_y + 8;
  SPRITE[1] = (unsigned char)(((int)s.x << 3) - s.cam_x + 8);
  SPRITE[2] = CURSOR_TILE;
  SPRITE[3] = gbc ? 8 : 0; // (GBC: its tile in bank 1)
  SPRITE[0] = y < 8 || y > (int)view_rows << 3 ? 0 : (unsigned char)(y + 16);
}

// the GB's: the cursor, A's tools, the panel and undo (TMAPTOOL's)
static unsigned char Edit(void) {
  const unsigned char* buttons = (const unsigned char*)ModDriver(0x44);
  unsigned char key, step;
  while (1) {
    s.cam_x = Glide(s.cam_x, Goal(s.x, max_x, 80));
    s.cam_y = Glide(s.cam_y, Goal(s.y, max_y, view_rows << 2));
    Background(1);
    Cursor();
    key = ModKey();
    if (!key) continue;
    if (key == KEY_MENU) return VIEW_MENU;
    v->request = key == KEY_UNDO ? TMAP_UNDO : key == KEY_REDO ? TMAP_REDO : key == KEY_INFO ? TMAP_PANEL : 0;
    if (v->request) return VIEW_TOOLS;
    if (key == KEY_ENTER) {
      stroke = 0; // (A's press starts a stroke)
      Use();
      continue;
    }
    step = *buttons & PADF_B ? 4 : 1;
    if (key == KEY_LEFT) s.x = s.x < step ? 0 : s.x - step;
    else if (key == KEY_RIGHT) s.x = s.x + step >= s.cols ? s.cols - 1 : s.x + step;
    else if (key == KEY_UP) s.y = s.y < step ? 0 : s.y - step;
    else if (key == KEY_DOWN) s.y = s.y + step >= s.rows ? s.rows - 1 : s.y + step;
    else continue;
    if ((*buttons & PADF_A) && s.tool == B_PENCIL) Use(); // a stroke
  }
}

// SGB fullscreen's: the d-pad scrolls
static void Scroll(void) {
  unsigned char pressed, held = 0, step;
  int was, now;
  while (1) {
    pressed = held & PADF_DPAD ? 0 : ModFrame();
    held = Background(1);
    if ((pressed & PADF_START) || (unsigned char)ModEvent() == KEY_ESCAPE) return;
    step = held & PADF_B ? RUN : WALK;
    was = (s.cam_y - 8) >> 3;
    if ((held & PADF_RIGHT) && (int)max_x > 0) s.cam_x = s.cam_x + step > (int)max_x ? (int)max_x : s.cam_x + step;
    else if ((held & PADF_LEFT) && (int)max_x > 0) s.cam_x = s.cam_x < step ? 0 : s.cam_x - step;
    if ((held & PADF_DOWN) && (int)max_y > 0) s.cam_y = s.cam_y + step > (int)max_y ? (int)max_y : s.cam_y + step;
    else if ((held & PADF_UP) && (int)max_y > 0) s.cam_y = s.cam_y < step ? 0 : s.cam_y - step;
    now = (s.cam_y - 8) >> 3;
    if (now != was) { // a row coming into view
      SnesRow(now > was ? now + SGB_ROWS - 1 : now);
      Background(1);
    }
  }
}

// the image read: the .asm, the tiles, the map; 0 if it couldn't be (said)
static unsigned char Open(void) {
  unsigned char i;
  for (i = 0; i < 64; i += 8) { // greys: white, light, dark, black
    ((unsigned int*)(s.colors + i))[0] = WHITE;
    ((unsigned int*)(s.colors + i))[1] = 23 | 23 << 5 | 23 << 10;
    ((unsigned int*)(s.colors + i))[2] = 15 | 15 << 5 | 15 << 10;
    ((unsigned int*)(s.colors + i))[3] = 0;
  }
  if (!FindAsm()) return Report(S_TMAP_NO_SIZE);
  if (s.rows > 32 || s.cols > 32) return Report(S_TMAP_TOO_BIG);
  if (!Load(tiles_name, TIL, 8)) return Report(S_TMAP_NO_TILES);
  s.tiles = (unsigned int)(size >> 4);
  if (!Load(v->name, MAP, 2)) return 0;
  Tiles();
  s.tool = B_PENCIL;
  s.magic = TMAP_MAGIC;
  return 1;
}

unsigned char ModuleMain(ViewContext* context) {
  unsigned char redraw = context->redraw, result = VIEW_MENU;
  TmapBegin(context);
  v->redraw = 0;
  if (s.magic != TMAP_MAGIC) { // the first time
    if (!Open()) return 0;
    v->records = 1;
  }
  view_rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  Range((unsigned int)s.cols << 3, sgb ? 256 : 160, &s.cam_x, &max_x);
  Range((unsigned int)s.rows << 3, (unsigned int)view_rows << 3, &s.cam_y, &max_y);
  if (!(redraw & TMAP_KEPT)) {
    ModHideBox(); // the host's loading box
    Show();
  }
  else if (redraw & TMAP_CELLS) Cells();
  if (!(redraw & TMAP_FOOTER)) Footer();
  if (sgb) Scroll();
  else result = Edit();
  Hide();
  TmapKeep();
  return result;
}
