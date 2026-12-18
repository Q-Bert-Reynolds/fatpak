// The PNG editor's cell view on the BG map (pngshow.h).
#include "pngshow.h"

unsigned char gbc, sgb;

static const unsigned char show_ring[16] = { // the cursor sprite: a ring of colour 3, one of colour 1 inside it
  0xFF, 0xFF, 0xFF, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xC3, 0x81, 0xFF, 0x81, 0xFF, 0xFF};

void ShowBegin(void) {
#ifdef HOST_TEST
  sgb = 0; // (ModDriver's 16-bit address)
#else
  sgb = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
#endif
  VBK = 0;
  gbc = !sgb && VBK != 0xFF; // DMG's reads $FF
}

static unsigned char Backdrop(void) { return gbc ? 128 : s.tiles < 256 ? 255 : 0; }

unsigned int ShowCell(int x, int y) {
  unsigned char t;
  unsigned int k;
  if (x < 0 || y < 0 || x >= s.cols || y >= s.rows) return (unsigned int)Backdrop() << 8 | 8; // (GBC: bank 1)
  k = PngCellIndex((unsigned char)x, (unsigned char)y);
  t = *PngAt(PNG_MAP, k);
  return (unsigned int)t << 8 | (*PngAt(PNG_ATTR, k) & 7) | (t < 128 ? 8 : 0);
}

void ShowPut(unsigned char x, unsigned char y) {
  unsigned char* to = BG_MAP + ((unsigned int)y << 5) + x;
  unsigned int t = ShowCell(x, y);
  VPut(to, t >> 8);
  if (gbc) {
    VBK = 1;
    VPut(to, (unsigned char)t);
    VBK = 0;
  }
}

void ShowCells(void) {
  unsigned char x, y;
  for (y = 0; y < 32; ++y)
    for (x = 0; x < 32; ++x) ShowPut(x, y);
}

void ShowTile(unsigned int t) {
  if (gbc) VBK = t < 128;
  VTile((unsigned char*)(t < 128 ? 0x9000 + (t << 4) : 0x8000 + (t << 4)), PngAt(PNG_TILES, t << 4));
  VBK = 0;
}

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

void Show(void) {
  unsigned char dots[16], i;
  unsigned int t;
  ModDraw(); // the host's rows, then a frame or two for a box's rows to go back
  ModFrame();
  ModFrame();
  ShowScroll(1);
  for (t = 0; t < s.tiles; ++t) ShowTile(t);
  for (i = 0; i < 16; ++i) dots[i] = i & 3 ? 0 : (i & 4 ? 0x22 : 0x88); // the backdrop: light grey dots
  VBK = gbc;
  if (gbc || s.tiles < 256) VTile((unsigned char*)0x8800 + ((Backdrop() - 128) << 4), dots);
  VTile((unsigned char*)0x8000 + (CURSOR_TILE << 4), show_ring); // ($8000 mode, as sprites are: GBC bank 1)
  VBK = 0;
  if (gbc) LoadPalettes(s.colors);
  else BGP = 0xE4;
  ShowCells();
}

// ModBackground's view: the map under the bars, its row 0 below the header
unsigned char ShowScroll(unsigned char mode) {
  unsigned int sx = s.cam_x & 511, sy = (s.cam_y - 8) & 255;
  return ModBackground(mode | (sgb ? (unsigned char)(sx >> 8) << 6 : 0), sy << 8 | (sx & 255));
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
