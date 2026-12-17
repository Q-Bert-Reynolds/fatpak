// MAPVIEW: a Beisbol .gbmap, viewed and (a v2 map) edited: the map editor's canvas (notes/MAP_EDITOR.md).
// The browser runs it with the map's folder as module_dir (src/browser/viewer.c's ViewMap, MapContext in
// mapview.h), and it runs the others through the host (MAP_RUN): MAPLOAD.MOD opens the map (a v2 map's
// document, MAPIMG.MOD its image; a v1 map's image is ASM.MOD's, cached) and carries out the menu's FILE
// choices, MAPEDIT.MOD the tool panel and the edits. What this draws is the image: the game's bytes.
//
// Each chunk (32x32 tiles) is drawn once into PSRAM the way map_loader.asm's DrawMapChunk draws it
// to the screen: the chunk's tile, then its background objects in order. Sprites aren't drawn. The
// screen is the BG map itself (ModBackground): the view moves with SCX and SCY and draws only the column
// or row of tiles coming into view, as the game does, crossing into the chunk's neighbours. Tiles 0-127
// are img/ui_font.tiles and 128-255 the map's tileset; the bars over it unless full screen; GBC: in the
// map's BG palettes, DMG/SGB: greys.
//
// The canvas (the GB's screen; SGB fullscreen only scrolls: the d-pad a pixel a frame, four with B held):
// a cursor sprite on a tile, which the d-pad moves (two tiles with B held), the view gliding after it; it
// stops at a chunk's side that isn't linked. A picks the object under it (the one on top), again the one
// under that (the selection's corners shown); with another tool, A uses it (MAPEDIT.MOD: a rectangle's two
// corners, the first marked). B tapped (not let go after running) lets go of the first corner, else goes
// back to the panel from a tool, else lets go of the selection. Select: the tool panel; Start (Escape): the
// host's menu; Ctrl+Z, Ctrl+Y, Delete. The header has the map's name (* first: edits not saved), the footer
// the cursor's chunk and tile, and the tool.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "../src/sgb/protocol.h"
#include "mapview.h"
#include "lib/mapdoc.h"
#include "view.h"
#ifndef HOST_TEST
#include "../src/fatfs/lib/ff.h" // FIL and FATFS, read through ModStat's pointers
#endif

// PSRAM blocks: nothing else uses $0200-$03FF while the browser runs this (the large-file add
// buffer starts at $0400, where ASM.MOD works)
#define IMG 0x0200    // then the cache: ROM0 (the key) and bank 1 (the map), 64 blocks
#define IMG_BLOCKS 64
#define TIL 0x0240    // tiles 0-255, 16 bytes each, 8 blocks
#define CHK 0x0248    // chunks as drawn: 4 blocks each, a row of 32 tiles then its 32 palettes (lib/mapdoc.h's
#define SLOTS 52      // MAP_CHK, MAP_SLOTS) chunk numbers below this keep theirs; the 9 after are drawn again each time

// map_loader.inc's format (lib/mapdoc.h has the objects' types and collisions)
#define MAP 0x4000 // where the wrapper puts the map
#define H_PALETTES 1 // header words
#define H_CHUNKS 7
#define NORTH 3 // a chunk's neighbours
#define EAST 4
#define SOUTH 5
#define WEST 6
#define CHUNK 32

#define WALK 1 // pixels a frame
#define RUN 4  // with B held
#define COLS (TB_COLS + 1) // BG map columns and rows kept drawn: the screen's and the one it's part way into
#define ROWS (TB_ROWS + 1)
#define SGB_COLS (SGBFS_WIDTH / 8 + 1) // SGB fullscreen's: 256x224 on the SNES (src/sgb/protocol.h)
#define SGB_ROWS (SGBFS_HEIGHT / 8 + 1)
#define HI_COLS (SGB_COLS * 2 - 1) // 512x448's (Hi-res): 65x57 of a 128x64 map
#define HI_ROWS (SGB_ROWS * 2 - 1)
#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
// ModBackground's modes in SGB fullscreen (src/sgb/display.asm's FsBackground): the SNES's map
#define SNES_CELLS 4 // a row (x << 8 | y) or column (| 0x8000) of the view's cells, each a SNES_CELL
#define SNES_CELL 5 // tile << 8 | palette
#define SNES_TILES 6 // the PSRAM window's 32 tiles, the first one's number
#define SNES_COLORS 7 // 8 palettes of 4 colours, their address

static MapContext* m;
static char text[96]; // the footer's text, an SGB's cells (TB_ROWS * 5) or palette packets
static unsigned short at, chunks; // the reader's place; the chunk table
static unsigned char count; // the chunks in it
static unsigned char cached[SLOTS], slots[11]; // drawn chunks; the view's, y >> 5 << 2 | x >> 5: 2x2, 3x3 at 512x448
static unsigned char slot, fill_tile, fill_pal; // Fill's
static unsigned char chunk, tx, ty, gbc; // the view: its chunk, its top left tile in it
static unsigned char quiet; // the footer's MAPEDIT.MOD's (MAP_SAID) till the cursor moves
static unsigned char ed[8]; // MapContext's cursor, anchor and box while it runs
#define cur ed
#define anc (ed + 2)
#define corners (ed + 4)
static unsigned char full, moved; // no bars (ModBackground's mode 2); the footer is behind the view
static unsigned char cam_x, cam_y; // its top left pixel in the chunk
// SGB fullscreen: the SNES has the background (SNES_*); its map's column of x is x + ox (& xmask: 64 wide,
// 128 at 512x448), which crossing east or west moves by 32, so the columns in view never meet themselves;
// rows the same at 512x448 (64 tall) with oy
static unsigned char sgb, hires, ox, oy, xmask, ymask, cols, rows;
// an SGB at 160x144 (ModBackground's modes 8 and 9, src/sgb/attributes.asm): its 4 palettes, the map's 0-3, and
// each screen cell's palette
#define SGB_PALETTES 8
#define SGB_CELLS 9
static unsigned char sgbgb, ax, ay, ac, attr_at; // (cells and packets in text: Bars' meanwhile)

#ifdef HOST_TEST
extern unsigned char host_vbk, host_bgp; // the tests' registers
#define VBK host_vbk
#define BGP host_bgp
#else
#define VBK (*(volatile unsigned char*)0xFF4F)
#define BGP (*(volatile unsigned char*)0xFF47)
#endif
#define BG_MAP ((unsigned char*)0x9800)
#define SPRITES ((unsigned char*)(OAM_BUFFER + (MODULE_SPRITE - 5) * 4)) // the canvas's 6: the selection's corners, the first corner, the cursor
#define CORNER_TILE 125 // their tiles ($8000 mode: past MAPEDIT.MOD's panel's; GBC bank 1)
#define MARK_TILE 126
#define CURSOR_TILE 127

// --- PSRAM ---------------------------------------------------------------------------------------

static unsigned char Byte(unsigned short a) {
  Window(IMG + (a >> 9));
  return WINDOW[a & 511];
}
static unsigned char Get(void) { return Byte(at++); } // at's byte
static unsigned short GetWord(void) { unsigned char lo = Get(); return lo | (unsigned short)Get() << 8; }

// --- Drawing chunks ------------------------------------------------------------------------------

// tiles [x1, x2) x [y1, y2) of slot's chunk, clipped to it, to fill_tile and fill_pal
static unsigned char hit_on, hit_x, hit_y, hit_k, hit_before, hb[4], hit_box[4]; // Hit's
// an object's tiles [x1, x2) x [y1, y2) into hb, Hit's (the union of what it draws)
static const char glyphs[] = COLLISION_GLYPHS; // (the overlay's: MapContext.overlay)
static void Cover(unsigned char x1, unsigned char y1, unsigned char x2, unsigned char y2) {
  if (x1 < hb[0]) hb[0] = x1;
  if (y1 < hb[1]) hb[1] = y1;
  if (x2 > hb[2]) hb[2] = x2;
  if (y2 > hb[3]) hb[3] = y2;
}
static void Fill(unsigned char x1, unsigned char y1, unsigned char x2, unsigned char y2) {
  unsigned char *row, i;
  if (x2 > CHUNK) x2 = CHUNK;
  if (y2 > CHUNK) y2 = CHUNK;
  Cover(x1, y1, x2, y2); // (the overlay's too)
  if (hit_on) return;
  for (; y1 < y2; ++y1) {
    Window(CHK + ((unsigned short)slot << 2) + (y1 >> 3));
    row = WINDOW + ((y1 & 7) << 6) + x1;
    for (i = x1; i < x2; ++i, ++row) {
      *row = fill_tile;
      row[CHUNK] = fill_pal;
    }
  }
}

// the stamp at image address s with its top left at sx, sy
static void Stamp(unsigned char sx, unsigned char sy, unsigned short s) {
  unsigned char w, h, r, c, uniform;
  unsigned short pals, k;
  if (!s) return;
  w = Byte(s);
  h = Byte(s + 1);
  pals = s + 2;
  for (r = 0; r < h; ++r) pals += w;
  uniform = Byte(pals) & 0x80;
  fill_pal = Byte(pals);
  for (r = 0, k = 0; r < h; ++r, ++sy)
    for (c = 0; c < w; ++c, ++k) {
      fill_tile = Byte(s + 2 + k);
      if (!uniform) fill_pal = Byte(pals + k);
      if ((unsigned char)(sx + c) < CHUNK && sy < CHUNK) Fill(sx + c, sy, sx + c + 1, sy + 1);
    }
}

static unsigned short ChunkAt(unsigned char index) {
  if (index >= count) return 0;
  at = chunks + ((unsigned short)index << 1);
  return GetWord();
}

// chunk index drawn into slot; or (hit_on) the last of its objects before hit_before that covers hit_x, hit_y
// into hit_k (MAP_NONE: none) and what it covers into hit_box
static void DrawChunk(unsigned char index) {
  unsigned short s;
  unsigned char t, x1, y1, x2, y2, w, h, cx, k = 0;
  fill_tile = fill_pal = 0;
  hit_k = MAP_NONE;
  if ((at = ChunkAt(index))) {
    fill_tile = Get();
    fill_pal = Get();
    at += 5;
  }
  Fill(0, 0, CHUNK, CHUNK);
  if (!at) return;
  while ((t = Get()) && k != hit_before) {
    hb[0] = hb[1] = 0xFF;
    hb[2] = hb[3] = 0;
    x1 = Get();
    y1 = Get();
    switch (t & 15) {
      case OBJ_TILE:
      case OBJ_TILE_FILL:
        fill_tile = Get();
        fill_pal = Get();
        x2 = x1 + 1;
        y2 = y1 + 1;
        if ((t & 15) == OBJ_TILE_FILL) {
          x2 = Get();
          y2 = Get();
        }
        Fill(x1, y1, x2, y2);
        break;
      case OBJ_STAMP:
        s = GetWord();
        Stamp(x1, y1, s);
        break;
      case OBJ_STAMP_FILL:
        s = GetWord();
        x2 = Get();
        y2 = Get();
        if (!s || !(w = Byte(s)) || !(h = Byte(s + 1))) break;
        for (; y1 < y2 && y1 < CHUNK; y1 += h)
          for (cx = x1; cx < x2 && cx < CHUNK; cx += w) Stamp(cx, y1, s);
        break;
      case 0: // MAP_OBJ_NONE: a collision only
        Cover(x1, y1, x1 + 1, y1 + 1);
        break;
      default: // MAP_OBJ_NONE_FILL, and what the loader skips the same way
        x2 = Get();
        Cover(x1, y1, x2, Get());
    }
    if (m->overlay && t >= 16) { // its collision's letter over what it covers
      fill_tile = glyphs[t >> 4];
      fill_pal = 0;
      Fill(hb[0], hb[1], hb[2], hb[3]);
    }
    t &= 0xF0;
    if (t == COLLISION_DOOR << 4 || t == COLLISION_TEXT << 4 || t == COLLISION_LEDGE << 4 || t == COLLISION_SCRIPT << 4) ++at;
    if (hit_x >= hb[0] && hit_x < hb[2] && hit_y >= hb[1] && hit_y < hb[3]) {
      hit_k = k;
      for (w = 0; w < 4; ++w) hit_box[w] = hb[w];
    }
    ++k;
  }
}

// DrawChunk's hit_on: chunk c's object on top at the cursor before before (MAP_NONE: all), hit_k
static void Hit(unsigned char c, unsigned char before) {
  hit_on = 1;
  hit_before = before;
  DrawChunk(c);
  hit_on = 0;
  hit_before = MAP_NONE;
}

static unsigned char Neighbour(unsigned char index, unsigned char side) {
  unsigned short a = ChunkAt(index);
  return a ? Byte(a + side) : index;
}

// the slot with chunk index drawn in it; scratch (0-3) for one past the cache
static unsigned char Slot(unsigned char index, unsigned char scratch) {
  slot = index;
  if (index >= SLOTS) slot = SLOTS + scratch;
  else if (cached[index]) return slot;
  else cached[index] = 1;
  DrawChunk(index);
  return slot;
}

// the view's chunk and its neighbours to the east and south: 2x2, 3x3 at 512x448
static void Slots(void) {
  unsigned char r, c, k = 0, row = chunk, at;
  for (r = 0; r != 2 + hires; ++r) {
    at = row;
    for (c = 0; c != 2 + hires; ++c) {
      slots[r << 2 | c] = Slot(at, k++);
      at = Neighbour(at, EAST);
    }
    row = Neighbour(row, SOUTH);
  }
}

// --- The screen ----------------------------------------------------------------------------------

#ifdef HOST_TEST
void VPut(unsigned char* to, unsigned char value); // the tests' harness
void VTile(unsigned char* to, const unsigned char* from);
void LoadPalettes(const unsigned char* colors);
#else
// a byte to VRAM outside mode 3
static void VPut(unsigned char* to, unsigned char value) __naked {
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

// a tile's 16 bytes to VRAM, each outside mode 3 (C's loop of VPut took most of a second for 256)
static void VTile(unsigned char* to, const unsigned char* from) __naked {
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

// the 8 BG palettes, 64 bytes
static void LoadPalettes(const unsigned char* colors) __naked {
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

// tile x, y of the view's chunk (0-63, 0-95 at 512x448: past 31 are the neighbours') in PSRAM: its tile, its
// palette CHUNK bytes on
static unsigned char* CellAt(unsigned char x, unsigned char y) {
  Window(CHK + ((unsigned short)slots[(y >> 5) << 2 | x >> 5] << 2) + ((y & 31) >> 3));
  return WINDOW + ((y & 7) << 6) + (x & 31);
}
// tile x, y of the view's chunk onto its BG map cell
static void Cell(unsigned char x, unsigned char y) {
  unsigned char tile, pal, *row = CellAt(x, y);
  unsigned char* to = BG_MAP + ((unsigned short)(y & 31) << 5) + (x & 31);
  tile = *row;
  pal = row[CHUNK] & 7;
  if (sgb) {
    ModBackground(SNES_CELL, (unsigned short)tile << 8 | pal);
    return;
  }
  VPut(to, tile);
  if (gbc) {
    VBK = 1;
    VPut(to, tile < 128 ? pal | 8 : pal); // the font's tiles are in bank 1
    VBK = 0;
  }
}
// an SGB at 160x144: the screen's cells, each its tile's under the cell's centre (the view moves a pixel at a
// time, the SGB's cells don't) in the map's palettes 0-3 (4-7 in 0), the bars' 0, into text (TB_ROWS * 5
// bytes, 4 cells a byte, the first in bits 7-6). Unless all: only if the view crossed a tile
#ifdef HOST_TEST
static void SGBCells(unsigned char now, unsigned char all) {
  unsigned char sx, sy, x, y, b = 0, p, *c = (unsigned char*)text;
  x = tx + ((cam_x & 4) >> 2);
  y = ty + ((cam_y & 4) >> 2);
  if (!all && x == ax && y == ay && chunk == ac) return;
  ax = x;
  ay = y;
  ac = chunk;
  attr_at = now;
  for (sy = 0; sy != TB_ROWS; ++sy, ++y)
    for (sx = 0; sx != TB_COLS; ++sx) {
      p = full || (sy && sy != TB_ROWS - 1) ? CellAt(x + sx, y)[CHUNK] : 0;
      b = b << 2 | (p & 4 ? 0 : p & 3);
      if ((sx & 3) == 3) *c++ = b;
    }
  ModBackground(SGB_CELLS, (unsigned short)text);
}
#else
static void SGBCells(unsigned char now, unsigned char all) __naked {
  now; all;
  __asm
	ld	d, a ;// now
	ld	a, [_cam_x]
	and	a, 4
	rrca
	rrca
	ld	hl, _tx
	add	a, [hl]
	ld	b, a ;// x
	ld	a, [_cam_y]
	and	a, 4
	rrca
	rrca
	ld	hl, _ty
	add	a, [hl]
	ld	c, a ;// y
	ld	a, e
	or	a, a
	jr	nz, .all
	ld	a, [_ax]
	cp	a, b
	jr	nz, .all
	ld	a, [_ay]
	cp	a, c
	jr	nz, .all
	ld	a, [_chunk]
	ld	hl, _ac
	cp	a, [hl]
	ret	z
.all:
	ld	a, b
	ld	[_ax], a
	ld	a, c
	ld	[_ay], a
	ld	a, [_chunk]
	ld	[_ac], a
	ld	a, d
	ld	[_attr_at], a
	ld	hl, _text
	ld	d, 0 ;// the screen row
.row:
	ld	a, [_full]
	or	a, a
	jr	nz, .map
	ld	a, d
	or	a, a
	jr	z, .bar
	cp	a, TB_ROWS - 1
	jr	nz, .map
.bar:
	xor	a, a
	ld	[hl+], a
	ld	[hl+], a
	ld	[hl+], a
	ld	[hl+], a
	ld	[hl+], a
	jr	.next
.map:
	ld	e, 0 ;// the screen column
.four:
	push	hl
	push	de
	ld	a, b
	add	a, e
	ld	l, a ;// its x
	ld	h, 4
.cell:
	push	hl
	push	bc
	push	de
	ld	a, l
	ld	e, c
	call	_CellAt
	ld	hl, CHUNK
	add	hl, bc
	ld	a, [hl] ;// its palette
	pop	de
	pop	bc
	pop	hl
	bit	2, a
	jr	z, .low
	xor	a, a
.low:
	and	a, 3
	sla	d
	sla	d
	or	a, d
	ld	d, a
	inc	l
	dec	h
	jr	nz, .cell
	ld	a, d
	pop	de
	pop	hl
	ld	[hl+], a
	ld	a, e
	add	a, 4
	ld	e, a
	cp	a, TB_COLS
	jr	nz, .four
.next:
	inc	c
	inc	d
	ld	a, d
	cp	a, TB_ROWS
	jr	nz, .row
	ld	a, SGB_CELLS
	ld	de, _text
	jp	_ModBackground
  __endasm;
}
#endif
// an SGB at 160x144: its 4 palettes, the map's 0-3 (colour 0, all four's, palette 0's); colors: 8 of 4 colours
static void SGBPalettes(const unsigned char* colors) {
  unsigned char i, *p = (unsigned char*)text; // 2 packets
  *p++ = 1; // PAL01
  for (i = 0; i < 14; ++i) *p++ = colors[i < 8 ? i : i + 2];
  *p++ = 0;
  *p++ = 9; // PAL23
  *p++ = colors[0];
  *p++ = colors[1];
  for (i = 18; i < 32; ++i) if ((i & 7) > 1) *p++ = colors[i];
  *p = 0;
  ModBackground(SGB_PALETTES, (unsigned short)text);
}
// SGB fullscreen: a row or column of cells from x, y on (each Cell a SNES_CELL)
static void Cells(unsigned char x, unsigned char y, unsigned char column) {
  if (sgb) ModBackground(SNES_CELLS, (unsigned short)(((x + ox) & xmask) | column) << 8 | ((y + oy) & ymask));
}
static void Column(unsigned char x) {
  unsigned char y;
  Cells(x, ty, 0x80);
  for (y = ty; y != ty + rows; ++y) Cell(x, y);
}
static void Row(unsigned char y) {
  unsigned char x;
  Cells(tx, y, 0);
  for (x = tx; x != tx + cols; ++x) Cell(x, y);
}
// ModBackground's mode and scroll: SGB's map at 512x448 (SGBFS_MAP_HIRES), bits 6-7 its x's 256s, bit 5 y's
static unsigned char Mode(unsigned char mode) { // (the GB's: 1, 2, 5; 8 on are an SGB's palettes and cells)
  return sgb ? mode | hires << 4 | (ox & 0x60) << 1 | (oy & CHUNK) : mode;
}
#define SCROLL ((unsigned short)cam_y << 8 | (unsigned char)cam_x)
static unsigned char Background(void) { return ModBackground(Mode(1 + full), SCROLL); } // the view: the buttons held

// the cursor's chunk, and its tile in it into xy (sgb: the view's)
static unsigned char Here(unsigned char* xy) {
  unsigned char c = chunk, cx = cur[0], cy = cur[1];
  if (sgb) {
    cx = tx;
    cy = ty;
  }
  if (cy >= CHUNK) c = Neighbour(c, SOUTH);
  if (cx >= CHUNK) c = Neighbour(c, EAST);
  xy[0] = cx & 31;
  xy[1] = cy & 31;
  return c;
}

// the bars: the map's name in the header (* first: edits not saved), the cursor's chunk and tile at the
// footer's left as the editor has its line and column, and A's tool
static void Bars(void) {
  char* end = text;
  unsigned char xy[2], c;
  if (m->dirty) *end++ = '*';
  *PutText(end, m->name) = 0;
  ModText(MOD_HEADER, 1, text);
  if (quiet) { // (MAPEDIT.MOD's message stays)
    quiet = 0;
    return;
  }
  c = Here(xy);
  end = PutNumber(ModString(text, S_MAP_CHUNK), c);
  end = PutNumber(PutText(end, "  "), xy[0]);
  end = PutNumber(PutText(end, ","), xy[1]);
  if (m->v2 && !sgb) end = ModString(PutText(end, "  "), S_MAP_TOOL_SELECT + m->tool);
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// the map over the screen: tiles 128-255 at $8800 (bank 0), 0-127 at $9000 (bank 1 on GBC), in
// the text's $8800 mode; the palettes; every cell in view. After the host has drawn its rows
static void Show(void) {
  unsigned short t;
  unsigned char i, y, colors[64];
  ModDraw(); // the host's rows, then a frame or two for a box's rows to go back to their map rows
  ModFrame();
  ModFrame();
  Background();
  Bars();
  if (sgb) for (i = 0; i < 8; ++i) { // the SNES's tiles: 8 blocks of 32 from PSRAM
    Window(TIL + i);
    ModBackground(SNES_TILES, i << 5);
  }
  else {
    for (t = 0; t < 256; ++t) {
      if (gbc) VBK = t < 128;
      Window(TIL + (t >> 5));
      VTile((unsigned char*)(t < 128 ? 0x9000 + (t << 4) : 0x8000 + (t << 4)), WINDOW + ((t & 31) << 4));
    }
    VBK = 0;
  }
  if (gbc || sgb || sgbgb) { // 8 palettes of 3 colours, the fourth black as the game loads them
    at = MAP + H_PALETTES;
    at = GetWord();
    for (i = 0, y = 0; i < 8; ++i) {
      for (t = 0; t < 6; ++t) colors[y++] = Get();
      colors[y++] = 0;
      colors[y++] = 0;
    }
    if (sgb) ModBackground(SNES_COLORS, (unsigned short)colors);
    else if (gbc) LoadPalettes(colors);
  }
  if (!gbc && !sgb) BGP = 0xE4;
  for (y = ty; y != ty + rows; ++y) Row(y);
  if (sgbgb) {
    SGBPalettes(colors);
    SGBCells((unsigned char)ModStat(MODULE_STAT_FRAMES), 1);
  }
  if (sgb) Background(); // sent before anything else draws
}

// the view's size and the SNES map's wrap: GB, SGB 256x224 or 512x448
static void Size(void) {
  cols = sgb ? (hires ? HI_COLS : SGB_COLS) : COLS;
  rows = sgb ? (hires ? HI_ROWS : SGB_ROWS) : ROWS;
  xmask = 63 | hires << 6;
  ymask = 31 | hires << 5;
}

// a step of the view (to the d-pad's held directions): step pixels, a column or row drawn as it
// comes into view (before the scroll that shows it)
static void Cross(unsigned char side) { // into the chunk's neighbour (the cursor's tiles, the canvas's the same)
  unsigned char d = side == EAST || side == SOUTH ? -CHUNK : CHUNK, i = side == NORTH || side == SOUTH;
  chunk = Neighbour(chunk, side);
  Slots();
  for (; i < 8; i += 2) if (i != 2 || anc[0] != MAP_NONE) ed[i] += d;
}
static void Step(unsigned char held, unsigned char step) {
  unsigned char nt;
  if (held & PADF_RIGHT) {
    if ((unsigned char)(cam_x + step) < cam_x) { tx -= CHUNK; ox += CHUNK; Cross(EAST); }
    cam_x += step;
    if ((nt = cam_x >> 3) != tx) { tx = nt; Column(tx + cols - 1); }
  }
  else if (held & PADF_LEFT) {
    if (step > cam_x) { tx += CHUNK; ox -= CHUNK; Cross(WEST); }
    cam_x -= step;
    if ((nt = cam_x >> 3) != tx) { tx = nt; Column(tx); }
  }
  if (held & PADF_DOWN) {
    if ((unsigned char)(cam_y + step) < cam_y) { ty -= CHUNK; oy += CHUNK; Cross(SOUTH); }
    cam_y += step;
    if ((nt = cam_y >> 3) != ty) { ty = nt; Row(ty + rows - 1); }
  }
  else if (held & PADF_UP) {
    if (step > cam_y) { ty += CHUNK; oy -= CHUNK; Cross(NORTH); }
    cam_y -= step;
    if ((nt = cam_y >> 3) != ty) { ty = nt; Row(ty); }
  }
}

// where the view is into m->view, the canvas's into m (for the host's menu, MAPEDIT.MOD), its sprites hidden
static void Keep(void) {
  unsigned char i, *v = m->view;
  v[0] = chunk;
  v[1] = tx;
  v[2] = ty;
  v[3] = cam_x;
  v[4] = cam_y;
  v[5] = ox;
  v[6] = oy;
  v[7] = hires;
  for (i = 0; i < 8; ++i) m->cursor[i] = ed[i];
  for (i = 0; i < 24; ++i) SPRITES[i] = 0;
}

// --- The canvas ----------------------------------------------------------------------------------

static const unsigned char sprite_tiles[48] = { // CORNER_TILE: the selection's top left; MARK_TILE: a
  0xFF, 0xFF, 0xFF, 0x81, 0xC0, 0xC0, 0xC0, 0x80, 0xC0, 0x80, 0xC0, 0x80, 0x00, 0x00, 0x00, 0x00, // rectangle's first
  0x00, 0x00, 0x00, 0x00, 0x3C, 0x3C, 0x24, 0x3C, 0x24, 0x3C, 0x3C, 0x3C, 0x00, 0x00, 0x00, 0x00, // corner; CURSOR_TILE:
  0xFF, 0xFF, 0xFF, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xFF, 0x81, 0xFF, 0xFF}; // TMAPVIEW's ring

// sprite n (SPRITES') on tile x, y of the view's 2x2 chunks; hidden off the view (the bars' rows too)
static void Sprite(unsigned char n, unsigned char x, unsigned char y, unsigned char tile, unsigned char attr) {
  unsigned char* o = SPRITES + (n << 2);
  x -= tx;
  y -= ty;
  o[1] = (x << 3) + 8 - (cam_x & 7);
  o[2] = tile;
  o[3] = attr | gbc << 3; // (GBC: the tiles in bank 1)
  o[0] = x < TB_COLS && (unsigned char)(y - !full) < (full ? TB_ROWS : TB_ROWS - 2) ? (y << 3) + 16 - (cam_y & 7) : 0;
}

// the selection's corners, a rectangle's first corner and the cursor
static void Marks(void) {
  unsigned char k;
  for (k = 0; k < 4; ++k)
    if (m->pick != MAP_NONE) Sprite(k, corners[k & 1 ? 2 : 0], corners[k & 2 ? 3 : 1], CORNER_TILE, (k & 1) << 5 | (k & 2) << 5);
    else SPRITES[k << 2] = 0;
  if (anc[0] != MAP_NONE) Sprite(4, anc[0], anc[1], MARK_TILE, 0);
  else SPRITES[16] = 0;
  Sprite(5, cur[0], cur[1], CURSOR_TILE, 0);
}

// the view a step (to a whole tile) towards the cursor, to keep it 2 tiles from the view's sides; not past a
// side of its chunk that links to itself (the chunk beside itself)
static unsigned char Open(unsigned char side) { return Neighbour(chunk, side) != chunk; }
static void Follow(void) {
  signed char x = (signed char)(cur[0] - tx), y = (signed char)(cur[1] - ty);
  unsigned char f = cam_x & 7, g = cam_y & 7;
  if (x < 2) {
    if (cam_x || Open(WEST)) Step(PADF_LEFT, f ? f : 8);
  }
  else if (x > TB_COLS - 3 && (cam_x < (CHUNK - TB_COLS) * 8 || Open(EAST))) Step(PADF_RIGHT, 8 - f);
  if (y < 3 - (signed char)full) {
    if (cam_y || Open(NORTH)) Step(PADF_UP, g ? g : 8);
  }
  else if (y > TB_ROWS - 4 + (signed char)full && (cam_y < (CHUNK - TB_ROWS) * 8 || Open(SOUTH))) Step(PADF_DOWN, 8 - g);
}

// the cursor step tiles to an arrow key's side: not past a side of its chunk that isn't linked (or, with a
// rectangle's first corner, any side), nor the view's 2x2 chunks (the view follows first)
static const unsigned char sides[4] = {EAST, WEST, SOUTH, NORTH};
static void Move(unsigned char key, unsigned char step) {
  unsigned char axis = key >= KEY_UP, back = key == KEY_LEFT || key == KEY_UP, xy[2], c, v;
  while (step--) {
    c = Here(xy);
    v = cur[axis];
    if (back ? !v : v == 2 * CHUNK - 1) return;
    if (xy[axis] == (back ? 0 : CHUNK - 1) && (anc[0] != MAP_NONE || Neighbour(c, sides[axis << 1 | back]) == c)) return;
    cur[axis] = back ? v - 1 : v + 1;
  }
}

// A with the select tool: the object on top under the cursor, or (the selection's there) the one under it
static void Pick(void) {
  unsigned char xy[2], c = Here(xy), k, *p = m->box;
  hit_x = xy[0];
  hit_y = xy[1];
  Hit(c, m->pick != MAP_NONE && m->pick_chunk == c ? m->pick + 1 : MAP_NONE);
  if (hit_k != m->pick || m->pick_chunk != c) Hit(c, MAP_NONE); // (the selection's not there: the one on top)
  else if (hit_k != MAP_NONE) {
    Hit(c, m->pick);
    if (hit_k == MAP_NONE) Hit(c, MAP_NONE); // (the bottom one: the top again)
  }
  m->pick = hit_k;
  m->pick_chunk = c;
  xy[0] = cur[0] & ~31; // the cursor's chunk's top left
  xy[1] = cur[1] & ~31;
  for (k = 0; k < 4; ++k) corners[k] = hit_box[k] + xy[k & 1] - (k >> 1);
}

// the canvas: until Start (VIEW_MENU) or something for MAPEDIT.MOD (MAP_RUN)
static unsigned char Canvas(void) {
  const unsigned char* buttons = (const unsigned char*)ModDriver(0x44);
  unsigned char key, tap = 0, i;
  VBK = gbc; // the sprites' tiles ($8000 mode: GBC bank 1)
  for (i = 0; i < 3; ++i) VTile((unsigned char*)0x8000 + ((CORNER_TILE + i) << 4), sprite_tiles + (i << 4));
  VBK = 0;
  while (1) {
    Background(); // (first: the host's footer may still be going by HBlank DMA into the bank VBK has)
    Follow();
    Marks();
    if (sgbgb) SGBCells((unsigned char)ModStat(MODULE_STAT_FRAMES), 0);
    if (tap && !(*buttons & PADF_B)) { // B tapped
      tap = 0;
      if (anc[0] != MAP_NONE) anc[0] = MAP_NONE;
      else if (m->tool != MAP_TOOL_SELECT) {
        key = MAP_ASK_PANEL;
        if (m->v2) break; // (a v1 map isn't edited)
      }
      else m->pick = MAP_NONE;
    }
    key = ModKey();
    if (!key) continue;
    if (key == KEY_MENU) {
      Keep();
      return VIEW_MENU;
    }
    if (key == KEY_BACKSPACE) tap = 1;
    else if (key >= KEY_LEFT && key <= KEY_DOWN) {
      if (*buttons & PADF_B) tap = 0; // (running)
      Move(key, *buttons & PADF_B ? 2 : 1);
      Bars();
    }
    else if (key == KEY_ENTER) {
      if (m->tool == MAP_TOOL_SELECT) {
        Pick();
        continue;
      }
      if (MAP_RECT_TOOL(m->tool) && anc[0] == MAP_NONE) {
        anc[0] = cur[0];
        anc[1] = cur[1];
        continue;
      }
      key = MAP_ASK_APPLY;
      if (m->v2) break; // (a v1 map isn't edited)
    }
    else if (key == KEY_INFO) {
      key = MAP_ASK_PANEL;
      if (m->v2) break; // (a v1 map isn't edited)
    }
    else if (key == KEY_UNDO || key == KEY_REDO) {
      key = key == KEY_UNDO ? MAP_ASK_UNDO : MAP_ASK_REDO;
      if (m->v2) break; // (a v1 map isn't edited)
    }
    else if (key == KEY_DELETE) {
      key = MAP_ASK_DELETE;
      if (m->v2) break; // (a v1 map isn't edited)
    }
  }
  Keep();
  m->request = key;
  m->run = key == MAP_ASK_PANEL ? MAP_TOOL : MAP_EDIT;
  return MAP_RUN;
}

// the view where m->view says (cleared for a new map): the canvas, or SGB fullscreen's scrolling: a pixel a
// frame, RUN with B held, steps for each frame since the last pass (one can take two when a column or row is
// drawn); the footer says where once the d-pad is let go (a row of text each step would slow it). Until Start
// (or Escape). A map the host kept on screen (only its boxes covered it, and it put back what they did) isn't
// drawn again unless it's another size; after an edit (kept 2) only its cells are (SGB fullscreen; a GB's all of it)
static unsigned char View(void) {
  unsigned char pressed, held = 0, step, frames, now, last, *v = m->view, y;
  chunk = v[0];
  tx = v[1];
  ty = v[2];
  cam_x = v[3];
  cam_y = v[4];
  ox = v[5];
  oy = v[6];
  for (y = 0; y < 8; ++y) ed[y] = m->cursor[y];
  quiet = m->request == MAP_SAID;
  m->request = 0;
  Slots();
  if (m->kept && v[7] == hires && (m->kept == 1 || sgb)) { // (an edit's: MAPEDIT.MOD's run let the host's
    // text have the $8800 tiles, so a GB's are loaded again, Show)
    Background();
    if (m->kept == 2) for (y = ty; y != ty + rows; ++y) Row(y);
    Bars();
  }
  else Show();
  if (!sgb) return Canvas();
  last = (unsigned char)ModStat(MODULE_STAT_FRAMES);
  while (1) {
    // SGB: while it moves, its own page each pass paces it, not ModFrame's (the host's rows, a page too);
    // a press meanwhile stays latched for the next ModFrame
    pressed = held & PADF_DPAD ? 0 : ModFrame();
    held = Background();
    now = (unsigned char)ModStat(MODULE_STAT_FRAMES);
    frames = now - last;
    last = now;
    if (frames > 16) frames = 16; // a pass waits for its page's ACK, a few frames
    if ((pressed & PADF_START) || (unsigned char)ModEvent() == KEY_ESCAPE) { // the keyboard's queue too, so it's not stale
      Keep();
      return VIEW_MENU;
    }
    step = held & PADF_B ? RUN : WALK;
    if (held & PADF_DPAD) {
      while (frames--) Step(held, step);
      Background(); // the new cells and scroll, one page
      moved = 1;
    }
    else if (moved && !full) {
      Bars();
      moved = 0;
    }
  }
}

// Start: VIEW_MENU (modules/view.h), the host's menu, after which it runs again with MAP_RESUME (the map,
// tiles and drawn chunks still in PSRAM), or with the menu's choice: any state but MAP_RESUME and MAP_PARSED
// is MAPLOAD.MOD's to carry out (MAP_RUN), which opens a new map, and the rest, through the others (mapview.h);
// they come back with MAP_PARSED (an image built: view it where m->view says, cleared for a new map) or MAP_RESUME
// a .png or .gif (any case): the PNG editor's (lib/pngdoc.h; the browser opens it as a map)
#ifdef HOST_TEST
static unsigned char Png(const char* name) {
  const char *ext = name, *rest;
  unsigned char c;
  for (; *name; ++name) if (*name == '.') ext = name + 1;
  c = ext[0] | 32;
  rest = c == 'p' ? "ng" : c == 'g' ? "if" : ""; // (a name's letter | 32 is never 0)
  return (ext[1] | 32) == rest[0] && (ext[2] | 32) == rest[1] && !ext[3];
}
#else
static unsigned char Png(const char* name) __naked {
  name;
  __asm
	ld	h, d
	ld	l, e
	ld	b, d
	ld	c, e
.png_find:
	ld	a, [hl+]
	or	a, a
	jr	z, .png_ext
	cp	a, 46
	jr	nz, .png_find
	ld	b, h
	ld	c, l ;// past the last "."
	jr	.png_find
.png_ext:
	ld	h, b
	ld	l, c
	ld	a, [hl+]
	or	a, 32
	ld	de, 0x6E67 ;// "ng"
	cp	a, 0x70 ;// "p"
	jr	z, .png_rest
	ld	de, 0x6966 ;// "if"
	cp	a, 0x67 ;// "g"
	jr	nz, .png_no
.png_rest:
	ld	a, [hl+]
	or	a, 32
	cp	a, d
	jr	nz, .png_no
	ld	a, [hl+]
	or	a, 32
	cp	a, e
	jr	nz, .png_no
	ld	a, [hl]
	or	a, a
	jr	nz, .png_no
	inc	a
	ret
.png_no:
	xor	a, a
	ret
  __endasm;
}
#endif

unsigned char ModuleMain(MapContext* context) {
  unsigned char i;
  m = context;
  if (Png(m->name)) {
    m->run = MAP_PNG_LOAD;
    return MAP_RUN;
  }
  if (m->state >= MAP_UNDO_STATE) { // EDIT > UNDO, REDO, DELETE: MAPEDIT.MOD's (a v1 map isn't edited)
    m->request = m->state - (MAP_UNDO_STATE - MAP_ASK_UNDO);
    m->state = MAP_RESUME;
    if (m->v2) {
      m->run = MAP_EDIT;
      return MAP_RUN;
    }
  }
  if (m->state != MAP_RESUME && m->state != MAP_PARSED) {
    m->run = MAP_LOAD;
    return MAP_RUN;
  }
  if (m->leave) { // the menu's CLOSE (OPEN AS, INFO) with edits not saved: MAPTOOL.MOD asks first
    m->run = MAP_TOOL;
    return MAP_RUN;
  }
  hit_before = MAP_NONE; // (DrawChunk's: all the objects)
  for (i = 0; i < SLOTS; ++i) cached[i] = 0;
  at = MAP + H_CHUNKS;
  chunks = at = GetWord();
  count = Byte(14) - 1; // MAPIMG.MOD's count in the key (MAPEDIT.MOD moves a chunk it edits past the rest), else
  if (count == 0xFF && chunks) for (count = 0, at = GetWord(); count < 255 && chunks + ((unsigned short)count << 1) < at; ++count);
  // (a v1 map's cache: the table's words, up to the first chunk's own bytes)
  VBK = 0;
  gbc = VBK != 0xFF; // DMG's reads $FF; GBC's the bank, the rest of it set
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  sgbgb = !gbc && (*(const unsigned char*)ModDriver(0x43) & (SYS_INFO_SGBFS | 1)) == 1; // (SYS_INFO_SGB)
  full = m->full; // SETTINGS > FULL SCREEN and RESOLUTION
  hires = sgb && m->hires;
  Size();
  ModHideBox(); // (the loaders')
  PutText(MAP_SAVE_NAME(m), m->name)[0] = 0; // (SAVE AS's to start from: the build's context is done with)
  return View();
}

#ifdef HOST_TEST
void HostRedraw(void) { Show(); } // the tests compare what scrolling drew with a fresh draw
#endif
