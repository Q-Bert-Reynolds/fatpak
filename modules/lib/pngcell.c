// The PNG editor's pixels and cells (pngdoc.h): the views', PNGTOOL.MOD's and PNGEXP.MOD's (their tiles and undo: pngundo.c).
#include "pngdoc.h"

// --- Pixels --------------------------------------------------------------------------------------



// --- RGB and RGBA: a pixel's colour is an entry in PNG_COLOURS ------------------------------------
// (statics, not locals: SDCC's code for a module's stack frames is big)

static unsigned char cell_c[4]; // a colour: R, G, B, A
static unsigned char cell_bytes[32], cell_n; // a cell's row: its bytes
static unsigned int cell_block, cell_off; // the cell's row's first byte: its block, offset in it

static unsigned char* Colour(unsigned char e) { return PngAt(PNG_COLOURS, (unsigned int)e << 2); }

#ifdef HOST_TEST
static unsigned char SameColour(unsigned char e) {
  unsigned char i, *p = Colour(e);
  for (i = 0; i < 4; ++i) if (p[i] != cell_c[i]) return 0;
  return 1;
}
#endif

// cell_c's pixel value: its entry, added if new; the table full, one of the same shade (none: the last)
#ifdef HOST_TEST
static unsigned int Entry(void) {
  static unsigned char e, n;
  n = *Colour(0);
  for (e = 1; e < n && !SameColour(e); ++e);
  if (e == n) {
    if (n < PNG_COLOURS_MAX) {
      PngCopy(Colour(n), cell_c, 4);
      *Colour(0) = n + 1;
    }
    else for (e = 1; e < n - 1 && (*Colour(e) ^ cell_c[0]) >= 64; ++e);
  }
  return *Colour(e) | (unsigned int)e << 8;
}
#else
typedef char png_colours_at[PNG_COLOURS == 0x0215 && PNG_COLOURS_MAX == 255 ? 1 : -1]; // (the asm's numbers)
static unsigned int Entry(void) __naked {
  __asm
	ld	a, $02 ;// PNG_COLOURS: both its blocks have this high byte
	ld	[$BD03], a
	ld	a, $15
	ld	[$BD02], a
	ld	a, [$BE00] ;// entry 0: the next free one, n
	ld	d, a
	ld	e, 1
.search:
	ld	a, e
	cp	a, d
	jr	nc, .new
	call	.at
	push	de
	ld	de, _cell_c
	ld	b, 4
.same:
	ld	a, [de]
	cp	a, [hl]
	jr	nz, .differ
	inc	de
	inc	hl
	dec	b
	jr	nz, .same
.differ:
	pop	de
	jr	z, .found
	inc	e
	jr	.search
.new:
	ld	a, d
	cp	a, 255 ;// PNG_COLOURS_MAX
	jr	nc, .full
	call	.at ;// entry n, made
	push	de
	ld	de, _cell_c
	ld	b, 4
.copy:
	ld	a, [de]
	ld	[hl+], a
	inc	de
	dec	b
	jr	nz, .copy
	pop	de
	ld	a, $15
	ld	[$BD02], a
	ld	a, d
	inc	a
	ld	[$BE00], a
	jr	.found
.full:
	ld	e, 1
.shade:
	ld	a, e
	inc	a
	cp	a, d
	jr	nc, .found
	call	.at
	ld	a, [_cell_c]
	xor	a, [hl]
	cp	a, 64
	jr	c, .found
	inc	e
	jr	.shade
.found:
	call	.at
	ld	c, [hl] ;// its red, and e: the pixel value
	ld	b, e
	ret
.at: ;// hl: entry e, its block in the window (block $15 + e / 128, offset e % 128 * 4); d, e kept
	ld	a, e
	rlca
	and	a, 1
	add	a, $15
	ld	[$BD02], a
	ld	a, e
	add	a, a
	add	a, a
	ld	l, a
	ld	a, e
	rlca
	rlca
	and	a, 1
	add	a, $BE
	ld	h, a
	ret
  __endasm;
}
#endif

unsigned int PngPaint(unsigned int old, unsigned char palette, unsigned char color) {
  unsigned char shade = 3 - color;
  if (png.bpp > 2) { // the grey with the alpha as it was
    cell_c[3] = Colour(old >> 8)[3];
    cell_c[0] = cell_c[1] = cell_c[2] = s.greys[shade];
    return Entry();
  }
  if (png.type == PNG_GIF) old = (unsigned int)s.inks[shade] << 8; // (its ink, with the grey below)
  if (png.type != PNG_INDEXED) return s.greys[shade] | (old & 0xFF00); // (the alpha as it was)
  if (((unsigned int)palette << 2 | shade) >= png.palette) palette = 0;
  return palette << 2 | shade;
}

// --- A cell's rows -------------------------------------------------------------------------------

static unsigned char cell_i, cell_o; // the pixel, its first byte in cell_bytes

static void Advance(unsigned int n) { // the cell's row n bytes on
  cell_off += n;
  cell_block += cell_off >> 9;
  cell_off &= 511;
}

// cell_n bytes from cell_block, cell_off into cell_bytes (write: back), crossing into the next block
#ifdef HOST_TEST
static void Bytes(unsigned char write) {
  unsigned int block = cell_block, off = cell_off;
  unsigned char k;
  Window(block);
  for (k = 0; k < cell_n; ++k, ++off) {
    if (off == 512) {
      off = 0;
      ++block;
      Window(block);
    }
    if (write) WINDOW[off] = cell_bytes[k];
    else cell_bytes[k] = WINDOW[off];
  }
}
#else
static void Bytes(unsigned char write) __naked {
  write;
  __asm
	ld	b, a
	ld	a, [_cell_n]
	ld	c, a
	ld	hl, _cell_block
	ld	a, [hl+]
	ld	h, [hl]
	ld	l, a
	ld	a, h ;// the window: high byte first
	ld	[$BD03], a
	ld	a, l
	ld	[$BD02], a
	ld	hl, _cell_off
	ld	a, [hl+]
	ld	h, [hl]
	ld	l, a
	ld	a, h
	add	a, $BE
	ld	h, a
	ld	de, _cell_bytes
.byte:
	ld	a, h
	cp	a, $C0
	jr	nz, .in
	ld	hl, _cell_block ;// past the window: the next block
	ld	a, [hl+]
	ld	h, [hl]
	ld	l, a
	inc	hl
	ld	a, h
	ld	[$BD03], a
	ld	a, l
	ld	[$BD02], a
	ld	hl, $BE00
.in:
	ld	a, b
	or	a, a
	jr	z, .read
	ld	a, [de]
	ld	[hl], a
	jr	.next
.read:
	ld	a, [hl]
	ld	[de], a
.next:
	inc	hl
	inc	de
	dec	c
	jr	nz, .byte
	ret
  __endasm;
}
#endif

// pixel cell_i of cell_bytes, 1 or 2 bytes a pixel: PngSample's, grey + alpha's alpha << 8, a GIF's index v as
// its palette red | v << 8 (PNG_PLTE: 2 blocks, v * 3 its red)
#ifdef HOST_TEST
static unsigned int Small(void) {
  unsigned char v = PngSample(cell_bytes, cell_i);
  if (png.type == PNG_GIF) return *PngAt(PNG_PLTE, v + ((unsigned int)v << 1)) | (unsigned int)v << 8;
  return v | (png.bpp == 2 ? (unsigned int)cell_bytes[cell_o + 1] << 8 : 0);
}
#else
typedef char png_small_at[PNG_PLTE == 0x020F && PNG_GIF == 8 && __builtin_offsetof(PngInfo, type) == 5 &&
                          __builtin_offsetof(PngInfo, bpp) == 6 ? 1 : -1]; // (the asm's numbers)
static unsigned int Small(void) __naked {
  __asm
	ld	a, [_cell_i]
	ld	c, a
	ld	b, 0
	ld	de, _cell_bytes
	call	_PngSample
	ld	c, a
	ld	b, 0
	ld	a, [_png + 5]
	cp	a, 8
	jr	z, .gif
	ld	a, [_png + 6]
	cp	a, 2
	ret	nz
	ld	a, [_cell_o]
	inc	a
	ld	e, a
	ld	d, 0
	ld	hl, _cell_bytes
	add	hl, de
	ld	b, [hl] ;// the alpha
	ret
.gif:
	ld	b, c
	ld	l, c
	ld	h, 0
	add	hl, hl
	add	hl, bc
	ld	a, b ;// (hl: v * 3 + v << 8: take v << 8 off)
	cpl
	inc	a
	add	a, h
	ld	h, a
	ld	a, $02 ;// the window: high byte first
	ld	[$BD03], a
	ld	a, h
	srl	a
	add	a, $0F
	ld	[$BD02], a
	ld	a, h
	and	a, 1
	add	a, $BE
	ld	h, a
	ld	c, [hl]
	ret
  __endasm;
}
#endif

static unsigned int Get(void) { // pixel cell_i of cell_bytes
  if (png.bpp > 2) {
    cell_c[3] = 255;
    PngCopy(cell_c, cell_bytes + cell_o, png.bpp);
    return Entry();
  }
  return Small();
}

static void Put(unsigned int pixel) { // pixel cell_i into cell_bytes (cleared first)
  static unsigned char v, k;
  v = (unsigned char)pixel;
  if (png.type == PNG_GIF) v = pixel >> 8; // (its index)
  if (!png.per) { // 8 bits
    if (png.bpp > 2) PngCopy(cell_bytes + cell_o, Colour(pixel >> 8), png.bpp);
    else {
      cell_bytes[cell_o] = v;
      if (png.bpp == 2) cell_bytes[cell_o + 1] = pixel >> 8;
    }
    return;
  }
  if (png.type != PNG_INDEXED) v >>= 8 - png.depth; // the grey back to its bits
  k = (1 << png.per) - 1; // the byte's last pixel
  cell_bytes[cell_i >> png.per] |= (v & ((1 << png.depth) - 1)) << ((k - (cell_i & k)) << (3 - png.per));
}

// a cell's row is depth x channels bytes (8 pixels): copied out, its pixels unpacked (in: packed, copied back)
void PngCell(unsigned char cx, unsigned char cy, unsigned int* pixels, unsigned char write) {
  unsigned char j;
  cell_n = png.per ? png.depth : png.bpp << 3;
  cell_block = s.rows_block;
  cell_off = 1; // (row 0's filter byte)
  for (j = cy; j; --j) Advance((png.stride + 1) << 3); // (8 rows: 8,200 bytes at most)
  Advance(PngTimes(cx, cell_n));
  for (j = 0; j < 8; ++j) {
    if (!write) Bytes(0);
    else for (cell_i = 0; cell_i < 32; ++cell_i) cell_bytes[cell_i] = 0;
    for (cell_i = cell_o = 0; cell_i < 8; ++cell_i, cell_o += png.bpp, ++pixels)
      if (write) Put(*pixels);
      else *pixels = Get();
    if (write) Bytes(1);
    Advance(png.stride + 1); // the next row
  }
}

unsigned char PngPalette(const unsigned int* pixels) {
  unsigned char count[8], i, best = 0;
  if (png.type != PNG_INDEXED) return 0;
  for (i = 0; i < 8; ++i) count[i] = 0;
  for (i = 0; i < 64; ++i) ++count[(pixels[i] >> 2) & 7];
  for (i = 1; i < 8; ++i) if (count[i] > count[best]) best = i;
  return best;
}

void PngTile(const unsigned int* pixels, unsigned char* tile) {
  unsigned char i, j, colour, lo, hi, v;
  for (j = 0; j < 8; ++j) {
    for (i = lo = hi = 0; i < 8; ++i) {
      v = (unsigned char)*pixels++;
      colour = 3 - PngShade(v);
      lo = lo << 1 | (colour & 1);
      hi = hi << 1 | colour >> 1;
    }
    *tile++ = lo;
    *tile++ = hi;
  }
}
