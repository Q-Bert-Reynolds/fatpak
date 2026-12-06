// TMAPVIEW: a Beisbol .tilemap (img2rgbds.py's: a tile number a byte, row by row) viewed, read only, with
// what its .asm says: the size (DEF _<NAME>_ROWS and _COLUMNS), the tiles (the "Tiles: INCBIN" file, from
// this folder), and the GBC colours (_<Name>Colors: two RGB middle colours a palette, white and black around
// them as the game's GBCSetTwoColorBGPalettes loads them; _<Name>PaletteMap: a palette a cell). The .asm is
// <name>.asm, or a folder's set's <folder>.asm (demo_, home_ and away_ dropped), from the tilemap's folder.
// A _2x image's entries are tile * 4 + its quarter (bit 0 the right half, bit 1 the bottom), drawn from the
// tile doubled; its palette map is the image's before doubling.
//
// The screen is the BG map itself (ModBackground, as MAPVIEW's): the tiles at their numbers ($8800 mode; GBC:
// 0-127 in VRAM bank 1, as MAPVIEW's font, since the host's text uses bank 0 there),
// the map at the BG map's top left, the rest a dotted backdrop; a map smaller than the view is centred, a
// bigger one scrolls a pixel a frame (four with B held). GBC: the image's palettes (greys without any);
// DMG and an SGB at 160x144: greys. SGB fullscreen: the SNES's map the same way (its tiles, cells and
// colours), rows drawn as they come into view.
//
// Controls (notes/MODULES.md): the d-pad scrolls, B held runs. Start (or Escape): the host's menu.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "view.h"

// PSRAM (the viewers' blocks)
#define ASM_BLOCK 0x0200 // the .asm, up to ASM_BLOCKS
#define ASM_BLOCKS 16
#define TIL 0x0210 // the tiles file, 256 tiles
#define OUT 0x0218 // the tiles as drawn (a _2x image's doubled), 32 a block; BACKDROP the last
#define MAP 0x0220 // the tilemap, up to 1024 entries
#define PAL 0x0222 // a palette a cell (rows * cols, a _2x image's before doubling)
#define BACKDROP 255

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
#define SNES_CELLS 4 // ModBackground's in SGB fullscreen (src/sgb/display.asm's FsBackground): a row of cells
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours
#define SGB_COLS 33 // the SNES's view: 256x224, a cell more each way
#define SGB_ROWS 29

#define WHITE (29 | 29 << 5 | 27 << 10) // Beisbol's COLOR_OFF_WHITE
#define WALK 1
#define RUN 4

#ifdef HOST_TEST
#define VBK host_vbk
#define BGP host_bgp
#else
#define VBK (*(volatile unsigned char*)0xFF4F)
#define BGP (*(volatile unsigned char*)0xFF47)
#endif
#define BG_MAP ((unsigned char*)0x9800)

static ViewContext* v;
static char line[96], upper[40], tiles_name[40], text[48];
static unsigned char lp, rows, cols, palettes, doubled, gbc, sgb, view_rows, state; // palettes: RGB lines read, 2 a palette
static unsigned long pos, size;
static unsigned int pals; // the palette map's entries so far
static unsigned char colors[64]; // 8 palettes of 4 BGR555 colours
static unsigned int cam_x, cam_y, max_x, max_y; // the view's top left in the map's pixels (negative: centred), its limit

static const unsigned char twice[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static unsigned char* At(unsigned int b, unsigned int offset) {
  Window(b + (offset >> 9)); // (selected each time: the host's calls move the window)
  return WINDOW + (offset & 511);
}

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
      if (i == 1) rows = n;
      else cols = n;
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
      if (palettes == 16) continue;
      c = colors + ((palettes >> 1) << 3) + 2 + ((palettes & 1) << 1);
      bgr = Number();
      bgr |= (unsigned int)Number() << 5;
      bgr |= (unsigned int)Number() << 10;
      c[0] = (unsigned char)bgr;
      c[1] = bgr >> 8;
      ++palettes;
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
  doubled = i > 3 && upper[i - 3] == '_' && upper[i - 2] == '2' && upper[i - 1] == 'X';
  PutText(text + i, ".asm")[0] = 0;
  if (Load(text, ASM_BLOCK, ASM_BLOCKS)) {
    Read();
    if (rows && cols) return 1;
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
  return rows && cols;
}

// --- The tiles -----------------------------------------------------------------------------------

// OUT: the tiles as the map uses them (a _2x image's: each tile's quarters doubled, 4 a tile), the backdrop
static void Tiles(void) {
  unsigned char t[16], o[16], i, q, *p;
  unsigned int k;
  for (k = 0; k < 256; ++k) {
    if (doubled) {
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
void VPut(unsigned char* to, unsigned char value);
void VTile(unsigned char* to, const unsigned char* from);
void LoadPalettes(const unsigned char* colors);
#else
static void VPut(unsigned char* to, unsigned char value) __naked { // a byte to VRAM outside mode 3
  to; value;
  __asm
	ld	b, a
	ld	h, d
	ld	l, e
	di
.vput:
	ldh	a, [$FF41] ;// STAT: mode 2 or 3 has bit 1
	and	a, 2
	jr	nz, .vput
	ld	[hl], b
	ei
	ret
  __endasm;
}
static void VTile(unsigned char* to, const unsigned char* from) __naked { // 16 bytes, each outside mode 3
  to; from;
  __asm
	ld	h, b
	ld	l, c
	ld	c, 16
.vtile:
	di
.vtwait:
	ldh	a, [$FF41]
	and	a, 2
	jr	nz, .vtwait
	ld	a, [hl+]
	ld	[de], a
	ei
	inc	de
	dec	c
	jr	nz, .vtile
	ret
  __endasm;
}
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

static unsigned int row_at[32], pal_at[32]; // each row's first entry in MAP and in PAL

// the map's cell x, y (signed: past the map, the backdrop) as tile << 8 | palette
static unsigned int Cell(int x, int y) {
  unsigned char t, p = 0;
  if (x < 0 || y < 0 || x >= cols || y >= rows) return BACKDROP << 8 | (palettes < 15 ? 7 : 0);
  t = *At(MAP, row_at[y] + x);
  if (palettes) {
    if (doubled) x >>= 1; // (pal_at has each row's: a _2x image's pairs share one)
    p = *At(PAL, pal_at[y] + x);
  }
  return (unsigned int)t << 8 | p;
}

// SGB fullscreen: the SNES map's row for the map's row y, its 33 cells from the view's left
static void SnesRow(int y) {
  int x = (int)cam_x >> 3, end = x + SGB_COLS;
  ModBackground(SNES_CELLS, (unsigned int)((unsigned char)x & 63) << 8 | ((unsigned char)y & 31));
  for (; x != end; ++x) ModBackground(SNES_CELL, Cell(x, y));
}

// ModBackground's view: the map under the bars, its row 0 below the header; SGB: bits 6-7 x's 256s
static unsigned char Background(void) {
  unsigned int sx = cam_x & 511, sy = (cam_y - 8) & 255;
  return ModBackground(1 | (sgb ? (unsigned char)(sx >> 8) << 6 : 0), sy << 8 | (sx & 255));
}

static void Footer(void) {
  char* end = PutNumber(text, cols);
  *end++ = 'x';
  end = PutNumber(end, rows);
  *end++ = ' ';
  end = PutNumber(end, size >> 4);
  end = PutText(end, Str(S_TMAP_TILES));
  if (palettes) {
    *end++ = ' ';
    end = PutNumber(end, (palettes + 1) >> 1);
    end = PutText(end, Str(S_TMAP_PALETTES));
  }
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// everything on screen: tiles, colours, cells
static void Show(void) {
  unsigned int t;
  unsigned char x, y, i;
  int r;
  ModDraw(); // the host's rows, then a frame or two for a box's rows to go back
  ModFrame();
  ModFrame();
  Background();
  if (sgb) {
    for (i = 0; i < 8; ++i) {
      Window(OUT + i);
      ModBackground(SNES_TILES, i << 5);
    }
    ModBackground(SNES_COLORS, (unsigned int)colors);
    for (r = ((int)cam_y - 8) >> 3, i = 0; i < SGB_ROWS; ++i, ++r) SnesRow(r);
    Background();
  }
  else {
    for (t = 0; t < 256; ++t) { // GBC: 0-127 in bank 1 (the host's text uses bank 0's $9000, as MAPVIEW found)
      if (gbc) VBK = t < 128;
      VTile((unsigned char*)(t < 128 ? 0x9000 + (t << 4) : 0x8000 + (t << 4)), At(OUT, t << 4));
    }
    VBK = 0;
    if (gbc) LoadPalettes(colors);
    else BGP = 0xE4;
    for (y = 0; y < 32; ++y)
      for (x = 0; x < 32; ++x) {
        unsigned char* to = BG_MAP + ((unsigned int)y << 5) + x;
        t = Cell(x, y);
        VPut(to, t >> 8);
        if (gbc) {
          VBK = 1;
          VPut(to, (t & 7) | ((unsigned char)(t >> 8) < 128 ? 8 : 0)); // the palette, bank 1 for 0-127
          VBK = 0;
        }
      }
  }
  Footer();
}

// the view's range: a map smaller than it centred, else 0 to the map less the view
static void Range(unsigned int map, unsigned int view, unsigned int* at, unsigned int* max) {
  if (map <= view) *at = *max = (unsigned int)-(int)((view - map) >> 1);
  else {
    *max = map - view;
    if ((int)*at < 0 || *at > *max) *at = 0;
  }
}

// a message box until a key; closes the viewer
static unsigned char Report(unsigned int id) {
  ModBox(Str(id));
  while (!ModKey());
  ModHideBox();
  return 0;
}

unsigned char ModuleMain(ViewContext* context) {
  unsigned char i, pressed, held = 0, step;
  unsigned int acc, pacc;
  int was, now;
  v = context;
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  VBK = 0;
  gbc = !sgb && VBK != 0xFF; // DMG's reads $FF
  view_rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  for (i = 0; i < 64; i += 8) { // greys: white, light, dark, black
    ((unsigned int*)(colors + i))[0] = WHITE;
    ((unsigned int*)(colors + i))[1] = 23 | 23 << 5 | 23 << 10;
    ((unsigned int*)(colors + i))[2] = 15 | 15 << 5 | 15 << 10;
    ((unsigned int*)(colors + i))[3] = 0;
  }
  if (!FindAsm()) return Report(S_TMAP_NO_SIZE);
  if (rows > 32 || cols > 32) return Report(S_TMAP_TOO_BIG);
  if (!Load(tiles_name, TIL, 8)) return Report(S_TMAP_NO_TILES);
  acc = (unsigned int)size; // (the tiles' size, for the footer: Load sets size)
  if (!Load(v->name, MAP, 2)) return 1;
  size = acc;
  for (i = 0, acc = pacc = 0; i < rows; ++i) {
    row_at[i] = acc;
    acc += cols;
    pal_at[i] = pacc;
    if (!doubled || (i & 1)) pacc += doubled ? cols >> 1 : cols;
  }
  Tiles();
  if (v->records) { cam_x = (unsigned int)v->top; cam_y = (unsigned int)v->cursor; }
  else cam_x = cam_y = 0;
  v->records = 1;
  Range((unsigned int)cols << 3, sgb ? 256 : 160, &cam_x, &max_x);
  Range((unsigned int)rows << 3, (unsigned int)view_rows << 3, &cam_y, &max_y);
  ModHideBox(); // the host's loading box
  Show();
  while (1) {
    pressed = sgb && (held & PADF_DPAD) ? 0 : ModFrame();
    held = Background();
    if ((pressed & PADF_START) || (unsigned char)ModEvent() == KEY_ESCAPE) {
      v->top = cam_x;
      v->cursor = cam_y;
      return VIEW_MENU;
    }
    step = held & PADF_B ? RUN : WALK;
    was = ((int)cam_y - 8) >> 3;
    if ((held & PADF_RIGHT) && (int)max_x > 0) cam_x = cam_x + step > max_x ? max_x : cam_x + step;
    else if ((held & PADF_LEFT) && (int)max_x > 0) cam_x = cam_x < step ? 0 : cam_x - step;
    if ((held & PADF_DOWN) && (int)max_y > 0) cam_y = cam_y + step > max_y ? max_y : cam_y + step;
    else if ((held & PADF_UP) && (int)max_y > 0) cam_y = cam_y < step ? 0 : cam_y - step;
    now = ((int)cam_y - 8) >> 3;
    if (sgb && now != was) { // a row coming into view
      SnesRow(now > was ? now + SGB_ROWS - 1 : now);
      Background();
    }
  }
}
