// The tilemap editor's shared part (lib/tmap.h): TMAPVIEW's and TMAPTOOL's image in PSRAM, its state, the BG map.
#include "tmap.h"

TmapState s;
ViewContext* v;
unsigned char gbc, sgb;

void TmapBegin(ViewContext* context) {
  unsigned char i, *p = (unsigned char*)&s;
  v = context;
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  VBK = 0;
  gbc = !sgb && VBK != 0xFF; // DMG's reads $FF
  Window(STATE);
  for (i = 0; i < sizeof(s); ++i) p[i] = v->records ? WINDOW[i] : 0;
}

void TmapKeep(void) {
  unsigned char i, *p = (unsigned char*)&s;
  Window(STATE);
  for (i = 0; i < sizeof(s); ++i) WINDOW[i] = p[i];
}

unsigned char* At(unsigned int b, unsigned int offset) {
  Window(b + (offset >> 9)); // (selected each time: the host's calls move the window)
  return WINDOW + (offset & 511);
}

unsigned int Times(unsigned char a, unsigned char b) {
  unsigned int r = 0, x = a;
  for (; b; b >>= 1, x <<= 1) if (b & 1) r += x;
  return r;
}

unsigned int Cell(int x, int y) {
  unsigned char t, p = 0, cols = s.cols;
  if (x < 0 || y < 0 || x >= cols || y >= s.rows) return BACKDROP << 8 | (s.palettes < 15 ? 7 : 0);
  t = *At(MAP, Times(y, cols) + x);
  if (s.palettes) // (a _2x image's palette map is the image's before doubling)
    p = *At(PAL, s.doubled ? Times((unsigned char)y >> 1, cols >> 1) + (x >> 1) : Times(y, cols) + x);
  return (unsigned int)t << 8 | p;
}

void PutCell(unsigned char x, unsigned char y) {
  unsigned char* to = BG_MAP + ((unsigned int)y << 5) + x;
  unsigned int t = Cell(x, y);
  VPut(to, t >> 8);
  if (gbc) {
    VBK = 1;
    VPut(to, (t & 7) | ((unsigned char)(t >> 8) < 128 ? 8 : 0)); // the palette, bank 1 for 0-127
    VBK = 0;
  }
}

void Cells(void) {
  unsigned char x, y;
  for (y = 0; y < 32; ++y)
    for (x = 0; x < 32; ++x) PutCell(x, y);
}

// ModBackground's view: the map under the bars, its row 0 below the header; SGB: bits 6-7 x's 256s
unsigned char Background(unsigned char mode) {
  unsigned int sx = s.cam_x & 511, sy = (s.cam_y - 8) & 255;
  return ModBackground(mode | (sgb ? (unsigned char)(sx >> 8) << 6 : 0), sy << 8 | (sx & 255));
}

void Hide(void) { SPRITE[0] = 0; }

void Snapshot(unsigned char swap) {
  unsigned int at, n = Times(s.rows, s.cols), copy = UNDO + ((unsigned int)s.head << 1);
  unsigned char b, *p;
  for (at = 0; at < n; ++at) {
    b = *At(MAP, at);
    p = At(copy, at);
    if (swap) {
      *p ^= b; // (b and the copy's swapped)
      b ^= *p;
      *p ^= b;
      *At(MAP, at) = b;
    }
    else *p = b;
  }
}

void Push(void) {
  Snapshot(0);
  s.head = (s.head + 1) & (UNDOS - 1);
  if (s.undos < UNDOS) ++s.undos;
  s.redos = 0;
  v->dirty = 1;
}

#ifndef HOST_TEST
void VPut(unsigned char* to, unsigned char value) __naked {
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

void VTile(unsigned char* to, const unsigned char* from) __naked {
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
#endif
