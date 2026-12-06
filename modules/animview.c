// ANIMVIEW: a Beisbol metasprite library (.gbms, RGBDS source from gbmapeditor) viewed, read only: the
// viewing half of the animation editor (notes/ANIMATION.md). The host (src/browser/viewer.c's ShowFileView)
// runs it with the file's folder as module_dir and passes its name.
//
// The file is read whole into PSRAM (ModLoad) and each global label's DB bytes become its record, as
// rgbasm would assemble them (v1: the deltas as Unity writes them): width, height, frame count, part
// count, frame 0's parts (Y, X, tile, attributes), then each later frame's changes. A label with no bytes
// (the library's own) isn't an animation; a record that doesn't hold together (counts, offsets past the
// parts, bytes left over or missing, a value that isn't a number) is listed but not drawn.
//
// The sprite tiles: img/maps/<name>_sprites.tiles, img/<name>_sprites.tiles or img/<name>_fx.tiles, from the
// file's folder or one above it, <name> the library's file name without MetaSprites, in snake case
// (WorldMetaSprites.gbms: img/maps/world_sprites.tiles; BaseballMetaSprites.gbms: img/baseball_fx.tiles).
// Without them each part is an outlined square.
//
// The list of animations comes first. The view composes a frame in software, the way the hardware draws
// sprites (part 0 on top, colour 0 clear, flips, OBP0/OBP1 greys), into text rows of raw tiles (ModTiles),
// over a checkerboard of 8-pixel squares (two dot patterns, so white pixels show) aligned to the origin;
// zoomed 4x, 2x or 1x, whichever fits every frame. Only the rows a changed part was or is on are drawn
// again (a row costs ~3 frames on DMG, mostly the host's upload, so playback skips poses to keep time). It
// plays at 30 poses a second (Beisbol's PLAY_BALL_SAMPLE_RATE, Unity's sampling). Not in SGB fullscreen yet:
// ModTiles is the GB's (TILEVIEW's SNES map path would need more than page 13's 220 bytes left).
//
// Controls (notes/MODULES.md): the list: Up/Down, A opens. The view: A plays or pauses, Left/Right a frame,
// Up/Down the previous/next animation, B back to the list. Start (or Escape): the host's menu.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "view.h"

// PSRAM (the viewers' blocks: nothing else uses $0200-$03FF while the browser runs this)
#define FILE_BLOCK 0x0200 // the file, up to FILE_BLOCKS
#define FILE_BLOCKS 48
#define TIL 0x0230 // sprite tiles 0-255, 16 bytes each
#define TIL_BLOCKS 8
#define REC 0x0238 // the records, one after another
#define REC_BYTES (16 * 512)
#define CLIP 0x0248 // the clips' table: CLIP_SIZE bytes each
#define STATE 0x0250 // st
#define CLIP_SIZE 64
#define MAX_CLIPS 64
#define NAME_SIZE 48 // a clip's: its label without GBMetaSprite, NUL ended
#define C_REC 48 // its record's offset in REC (2 bytes)
#define C_BAD 50 // 1: it can't be drawn

#define MAX_PARTS 40
#define STEP 2 // frames a pose
#define OBP0 0xE4 // Beisbol's SET_DEFAULT_PALETTE: DMG_PAL_BDLW, DMG_PAL_DLWW
#define OBP1 0x90

#define S_LIST 0 // the screens
#define S_VIEW 1

static ViewContext* v;
// kept across the menu (in PSRAM at STATE): the clips, the selected one, its frame, the screen, the tileset was
// found, playing
static struct { unsigned char clips, clip, cursor, screen, have_tiles, playing; } st;
#define clips st.clips
#define clip st.clip
#define cursor st.cursor
#define screen st.screen
#define have_tiles st.have_tiles
#define playing st.playing
static unsigned char top, rows; // the list's first row; text rows
static unsigned long pos, size; // the file's reader
static char line[80];
static unsigned char lp; // line's next character
static unsigned int rec_end; // the records' bytes so far
static unsigned char bad; // the clip being read has something that isn't its record's

// the clip's record
static unsigned int rec, dp; // its offset; the next frame's delta
static unsigned char frames, parts, frame;
static unsigned char pose[MAX_PARTS * 4];
static int sx0, sy0; // the source pixel at the view's top left
static unsigned char zs, span; // zoom 1 << zs; source pixels a tile, 8 >> zs
static unsigned char dirty[32]; // text rows to draw again

static unsigned char out[TB_COLS * 16]; // a row of tiles
static unsigned char tile[24]; // a part's lines as they show (PartTile)
static char text[NAME_SIZE + 4];

static const unsigned char doubled[16] = { // 4 pixels of a plane, each twice
  0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};
static const unsigned char quad[4] = {0x00, 0x0F, 0xF0, 0xFF}; // 2 pixels, each 4 times
static const unsigned char dots[32] = { // the checkerboard's squares: sparse dots, then every other pixel
  0x88, 0, 0, 0, 0x22, 0, 0, 0, 0x88, 0, 0, 0, 0x22, 0, 0, 0,
  0xAA, 0, 0x55, 0, 0xAA, 0, 0x55, 0, 0xAA, 0, 0x55, 0, 0xAA, 0, 0x55, 0};
static const unsigned char reversed[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};

// --- PSRAM ---------------------------------------------------------------------------------------

// (selected each time: the host's calls move the window)
static unsigned char* At(unsigned int b, unsigned int offset) {
  b += offset >> 9;
  Window(b);
  return WINDOW + (offset & 511);
}
static unsigned char RecByte(unsigned int offset) { return *At(REC, offset); }
static unsigned char* Clip(unsigned char c) { return At(CLIP, (unsigned int)c << 6); }

// --- Reading -------------------------------------------------------------------------------------

// the file's next line into line (cut at its size), comments dropped; 0 at the end
static unsigned char ReadLine(void) {
  unsigned char n = 0, c, comment = 0;
  if (pos >= size) return 0;
  while (pos < size) {
    c = *At(FILE_BLOCK, (unsigned int)pos);
    ++pos;
    if (c == '\n') break;
    if (c == ';') comment = 1;
    if (!comment && c != '\r' && n < sizeof(line) - 1) line[n++] = c;
  }
  line[n] = 0;
  lp = 0;
  return 1;
}

static unsigned char IsName(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '#' || c == '@';
}
static void Space(void) { while (line[lp] == ' ' || line[lp] == '\t') ++lp; }

// a number at lp (decimal, -, $hex) into n: 0 if it isn't one
static unsigned char Number(unsigned char* n) {
  unsigned char neg = 0, digits = 0, hex = 0, d, c;
  unsigned int value = 0;
  Space();
  if (line[lp] == '-') { neg = 1; ++lp; }
  if (line[lp] == '$') { hex = 1; ++lp; }
  while (1) {
    c = line[lp];
    d = c - '0';
    if (d > 9) {
      d = (c | 0x20) - 'a' + 10;
      if (!hex || d < 10 || d > 15) break;
    }
    value = hex ? value << 4 : (value << 3) + (value << 1);
    value += d;
    if (value > 0xFFF) return 0;
    ++digits;
    ++lp;
  }
  if (!digits || (neg ? value > 128 : value > 255)) return 0;
  *n = neg ? -(unsigned char)value : (unsigned char)value;
  return 1;
}

// the record ends: kept as a clip if it has bytes (else it was the library's label); 0 if it fits
static unsigned char Check(unsigned int r, unsigned int n) {
  unsigned int p;
  unsigned char f, count, ps, k;
  if (n < 4) return 1;
  ps = RecByte(r + 3);
  if (!ps || ps > MAX_PARTS || !RecByte(r + 2)) return 1;
  p = 4 + ((unsigned int)ps << 2);
  for (f = RecByte(r + 2); --f; ) {
    if (p >= n) return 1;
    count = RecByte(r + p++);
    for (k = 0; k < count; ++k, p += 2) if (p + 2 > n || RecByte(r + p) >= (ps << 2)) return 1;
  }
  return p != n;
}
static void EndClip(void) {
  unsigned char* c;
  unsigned int r, n;
  if (clips == MAX_CLIPS) return;
  c = Clip(clips);
  r = *(unsigned int*)(c + C_REC);
  n = rec_end - r;
  if (!n) return; // a label with no bytes, (the library's)
  bad |= Check(r, n);
  Clip(clips)[C_BAD] = bad;
  ++clips;
}

// a global label at line's start: a new clip's name (GBMetaSprite dropped)
static void Label(unsigned char end) {
  unsigned char i = 0, from = 0, *c;
  const char* prefix = "GBMetaSprite";
  while (prefix[from] && line[from] == prefix[from]) ++from;
  if (prefix[from] || from == end) from = 0;
  if (clips == MAX_CLIPS) return;
  c = Clip(clips);
  while (from < end && i < NAME_SIZE - 1) c[i++] = line[from++];
  c[i] = 0;
  *(unsigned int*)(c + C_REC) = rec_end;
  bad = 0;
}

// the file into clips: each global label and the DB bytes after it, to the next label or directive
static void Read(void) {
  unsigned char open = 0, end, n;
  clips = 0;
  rec_end = 0;
  pos = 0;
  while (ReadLine()) {
    if (IsName(line[0]) && !(line[0] >= '0' && line[0] <= '9')) { // a label, or a directive at the line's start
      for (end = 0; IsName(line[end]); ++end);
      if (open) EndClip();
      open = line[end] == ':';
      if (open) {
        Label(end);
        lp = end;
        while (line[lp] == ':') ++lp;
      }
      else continue;
    }
    else if (line[0] == '.') { // a local label (.frame0)
      for (lp = 1; IsName(line[lp]); ++lp);
      while (line[lp] == ':') ++lp;
    }
    Space();
    if (!line[lp]) continue;
    if (!open) continue;
    if ((line[lp] | 0x20) == 'd' && (line[lp + 1] | 0x20) == 'b' && (line[lp + 2] == ' ' || line[lp + 2] == '\t')) {
      lp += 2;
      while (1) {
        if (!Number(&n)) { bad = 1; break; }
        if (rec_end < REC_BYTES) *At(REC, rec_end++) = n;
        else bad = 1;
        Space();
        if (!line[lp]) break;
        if (line[lp] != ',') { bad = 1; break; }
        ++lp;
      }
    }
    else bad = 1; // something else in a record (DW, an INCLUDE...)
  }
  if (open) EndClip();
}

// the sprite tiles from the library's name ("WorldMetaSprites.gbms": "world"), at each folder and suffix
static const char places[] = "img/maps/\0_sprites.tiles\0img/\0_sprites.tiles\0img/\0_fx.tiles\0img/maps/\0_fx.tiles\0";
static void Tiles(void) {
  char name[24], *end;
  unsigned char i = 0, n = 0, k;
  const char *s = v->name, *cut = "MetaSprites.", *place = places;
  ModuleLoad load;
  for (; s[i] && s[i] != '.' && n < sizeof(name) - 2; ++i) {
    for (k = 0; cut[k] && s[i + k] == cut[k]; ++k);
    if (!cut[k]) break;
    k = s[i];
    if (k >= 'A' && k <= 'Z') {
      if (n) name[n++] = '_';
      k += 32;
    }
    name[n++] = k;
  }
  name[n] = 0;
  for (i = 0; i < 4; ++i) {
    end = PutText(text, place);
    while (*place++);
    end = PutText(PutText(end, name), place);
    while (*place++);
    *end = 0;
    load.block = TIL;
    load.blocks = TIL_BLOCKS;
    if (!ModLoad(text, &load)) { have_tiles = 1; return; }
  }
}

// --- A clip's frames -----------------------------------------------------------------------------

static void Mark(unsigned char at);

// (each pose change marks the rows its part was and is on: Mark)
static void FrameZero(void) {
  unsigned char i, n = parts << 2, b;
  for (i = 0; i < n; ++i)
    if ((b = RecByte(rec + 4 + i)) != pose[i]) {
      Mark(pose[i & ~3]);
      pose[i] = b;
      Mark(pose[i & ~3]);
    }
  dp = rec + 4 + n;
  frame = 0;
}
// the next frame, frame 0 after the last (as the game's counter goes back)
static void NextFrame(void) {
  unsigned char count, at;
  if (frame + 1 >= frames) { FrameZero(); return; }
  for (count = RecByte(dp++); count; --count) {
    at = RecByte(dp++);
    Mark(pose[at & ~3]);
    pose[at] = RecByte(dp++);
    Mark(pose[at & ~3]);
  }
  ++frame;
}
static void Seek(unsigned char f) {
  FrameZero();
  while (frame != f) NextFrame();
}

// the clip's record, its box over every frame, and the zoom and view that fit it
static unsigned char Open(void) {
  unsigned char* c = Clip(clip);
  unsigned char f, p, x, y, w, h, min_x = 255, max_x = 0, min_y = 255, max_y = 0; // biased: signed ^ 0x80
  if (c[C_BAD]) return 0;
  rec = *(unsigned int*)(c + C_REC);
  frames = RecByte(rec + 2);
  parts = RecByte(rec + 3);
  FrameZero();
  for (f = 0; f < frames; ++f) {
    for (p = 0; p < parts << 2; p += 4) {
      y = pose[p] ^ 0x80;
      x = pose[p + 1] ^ 0x80;
      if (x < min_x) min_x = x;
      if (x > max_x) max_x = x;
      if (y < min_y) min_y = y;
      if (y > max_y) max_y = y;
    }
    NextFrame();
  }
  w = max_x - min_x; // the box, less a part's 8
  h = max_y - min_y;
  // the largest zoom with a tile's margin all round: the view's source pixels, less that and a part's 8
  f = (rows << 2) - 16; // 2x
  zs = 0;
  if (w <= 64 && h <= f) zs = 1;
  f = (rows << 1) - 12; // 4x
  if (w <= 28 && h <= f) zs = 2;
  span = 8 >> zs;
  f = rows << 2; // half the view's size in source pixels
  p = 80;
  for (x = zs; x; --x) { f >>= 1; p >>= 1; }
  w = min_x + (w >> 1) + 4; // the box's centre (biased; cut at 127)
  if (w < min_x) w = 255;
  h = min_y + (h >> 1) + 4;
  if (h < min_y) h = 255;
  sx0 = w;
  sx0 -= 128;
  sx0 -= p; // less half the view
  sy0 = h;
  sy0 -= 128;
  sy0 -= f;
  *(unsigned char*)&sx0 &= ~(span - 1); // tiles on whole source pixels, so each is in one checker square
  *(unsigned char*)&sy0 &= ~(span - 1);
  FrameZero();
  return 1;
}

// --- Drawing -------------------------------------------------------------------------------------

// a coordinate (a part's Y or X) in the view, + 8: 1-167 (the part is on it, partly), else 0
static unsigned char Place(unsigned char at, int origin) {
  int u = (signed char)at - origin + 8;
  return u > 0 && u < 168 ? (unsigned char)u : 0;
}
static unsigned char Shift(void) { return 3 - zs; } // a tile's source pixels as a shift (span = 1 << it)

// the rows a part with this Y is on into dirty
static void Mark(unsigned char at) {
  unsigned char a, b, u = Place(at, sy0), s = Shift();
  if (!u) return;
  a = u < 8 ? 0 : (u - 8) >> s;
  b = (u - 1) >> s;
  if (b >= rows) b = rows - 1;
  for (; a <= b; ++a) dirty[a] = 1;
}

static unsigned char Flip(unsigned char b) { return reversed[b & 15] << 4 | reversed[b >> 4]; }

// part p's tile as it shows: each line's shade planes and mask (flipped, OBP0 or OBP1's greys) into tile
// (3 bytes a line); the tileset's tile, or an outlined square
static void PartTile(unsigned char p) {
  unsigned char i, lo, hi, a, b, m, *src = At(TIL, (unsigned int)pose[p + 2] << 4), *t = tile;
  unsigned char attr = pose[p + 3], obp = attr & 0x10 ? OBP1 : OBP0, k[8];
  for (i = 0; i < 8; ++i, obp >>= 1) k[i] = obp & 1 ? 0xFF : 0; // OBP's bits as masks: colour c's shade in 2c, 2c + 1
  for (i = 0; i < 8; ++i) {
    m = (attr & 0x40 ? 7 - i : i) << 1;
    lo = src[m];
    hi = src[m + 1];
    if (!have_tiles) { lo = 0; hi = !i || i == 7 ? 0xFF : 0x81; }
    if (attr & 0x20) { lo = Flip(lo); hi = Flip(hi); }
    a = lo & ~hi; // colour 1's pixels, 2's, 3's
    b = hi & ~lo;
    m = lo & hi;
    *t++ = (a & k[2]) | (b & k[4]) | (m & k[6]);
    *t++ = (a & k[3]) | (b & k[5]) | (m & k[7]);
    *t++ = lo | hi;
  }
}

// a line's plane zoomed (1 << zs bytes) and shifted right off pixels into strip: (1 << zs) + 1 bytes
static unsigned char strip[3][5], off;
static void Strip(unsigned char v, unsigned char* to) {
  unsigned char i, n = 1 << zs, e[4], prev = 0;
  if (zs == 2) { e[0] = quad[v >> 6]; e[1] = quad[v >> 4 & 3]; e[2] = quad[v >> 2 & 3]; e[3] = quad[v & 3]; }
  else if (zs) { e[0] = doubled[v >> 4]; e[1] = doubled[v & 15]; }
  else e[0] = v;
  for (i = 0; i < n; ++i) {
    *to++ = prev << (8 - off) | e[i] >> off; // (8 - 0: SDCC shifts a byte by 8 to 0)
    prev = e[i];
  }
  *to = off ? prev << (8 - off) : 0;
}

static unsigned char fill_x, fill_span, strip_n;

// out: the checkerboard's tiles, a column's square from bit 3 of x (start, then span more each column)
static void Fill(unsigned char start, unsigned char step) __naked {
  start; step;
  __asm
	ld	[_fill_x], a
	ld	a, e
	ld	[_fill_span], a
	ld	hl, _out
	ld	e, TB_COLS
.fcol:
	ld	a, [_fill_x]
	and	a, 8
	add	a, a ;// the square: dots' first 16 bytes or its next
	ld	bc, _dots
	add	a, c
	ld	c, a
	jr	nc, .fnc
	inc	b
.fnc:
	ld	d, 16
.fcopy:
	ld	a, [bc]
	inc	bc
	ld	[hl+], a
	dec	d
	jr	nz, .fcopy
	ld	a, [_fill_span]
	ld	d, a
	ld	a, [_fill_x]
	add	a, d
	ld	[_fill_x], a
	dec	e
	jr	nz, .fcol
	ret
  __endasm;
}

// the strips into out's line l from column k (signed) on, strip_n columns, those in view
static void Merge(unsigned char k, unsigned char l) __naked {
  k; l;
  __asm
	ld	d, a ;// the column
	ld	a, e
	add	a, a
	ld	e, a ;// the line's offset in a tile
	ld	hl, _strip
	ld	a, [_strip_n]
	ld	c, a
.mloop:
	ld	a, d
	cp	a, TB_COLS ;// (a negative column too)
	jr	nc, .mnext
	push	hl
	push	de
	push	bc
	ld	l, d
	ld	h, 0
	add	hl, hl
	add	hl, hl
	add	hl, hl
	add	hl, hl
	ld	d, 0
	add	hl, de
	ld	de, _out
	add	hl, de
	ld	d, h
	ld	e, l ;// de: the tile's line
	ld	hl, sp+4
	ld	a, [hl+]
	ld	h, [hl]
	ld	l, a ;// hl: the strips' column
	ld	b, [hl] ;// plane 0
	ld	a, l
	add	a, 5
	ld	l, a
	jr	nc, .m1
	inc	h
.m1:
	ld	c, [hl] ;// plane 1
	ld	a, l
	add	a, 5
	ld	l, a
	jr	nc, .m2
	inc	h
.m2:
	ld	a, [hl] ;// the mask
	ld	h, a
	cpl
	ld	l, a
	ld	a, b
	and	a, h
	ld	b, a
	ld	a, c
	and	a, h
	ld	c, a
	ld	a, [de]
	and	a, l
	or	a, b
	ld	[de], a
	inc	de
	ld	a, [de]
	and	a, l
	or	a, c
	ld	[de], a
	pop	bc
	pop	de
	pop	hl
.mnext:
	inc	hl
	inc	d
	dec	c
	jr	nz, .mloop
	ret
  __endasm;
}

// text row r: the checkerboard, then the parts on it, the last first (part 0 on top)
static void Row(unsigned char r) {
  unsigned char s = Shift(), ry = (r << s) + 8, l, p, ux, uy, sy, i;
  signed char col;
  const unsigned char* t;
  Fill(((unsigned char)sx0 & 7) | (((unsigned char)(sx0 >> 3) ^ (unsigned char)((sy0 + (r << s)) >> 3)) & 1) << 3, span);
  strip_n = (1 << zs) + 1;
  for (p = parts << 2; p; ) {
    p -= 4;
    if (!(uy = Place(pose[p], sy0)) || !(ux = Place(pose[p + 1], sx0))) continue;
    if ((unsigned char)(uy + 8) <= ry || uy >= (unsigned char)(ry + span)) continue;
    col = (signed char)((ux >> s) - (1 << zs)); // its first tile (the view's x is ux - 8), and the pixels into it
    if (col >= TB_COLS) continue;
    off = (ux & (span - 1)) << zs;
    PartTile(p);
    for (l = 0; l < 8; ++l) {
      sy = ry + (l >> zs) - uy;
      if (sy > 7) continue;
      if (!(l & ((1 << zs) - 1))) { // a source line's strips
        t = tile + sy + (sy << 1);
        for (i = 0; i < 3; ++i) Strip(t[i], strip[i]);
      }
      Merge(col, l);
    }
  }
  ModTiles(r, out);
}

static void Draw(void) {
  unsigned char r;
  for (r = 0; r < rows; ++r) if (dirty[r]) { Row(r); dirty[r] = 0; }
}

// --- The screens ---------------------------------------------------------------------------------

static void Footer(void) {
  char* end = text;
  unsigned char* c = Clip(clip);
  unsigned int r = *(unsigned int*)(c + C_REC);
  if (c[C_BAD]) end = PutText(end, Str(S_ANIM_BAD));
  else if (screen == S_VIEW) {
    end = PutText(end, Str(S_ANIM_FRAME));
    end = PutNumber(end, frame + 1);
    *end++ = '/';
    end = PutNumber(end, frames);
  }
  else {
    end = PutNumber(end, RecByte(r + 2));
    end = PutText(end, Str(S_ANIM_FRAMES));
    end = PutNumber(end, RecByte(r + 3));
    end = PutText(end, Str(S_ANIM_PARTS));
  }
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// clip i's name into text ("" past the last)
static void Name(unsigned char i) {
  unsigned char k = 0, *c = Clip(i);
  if (i < clips) for (; c[k]; ++k) text[k] = c[k];
  text[k] = 0;
}

// the list: a clip a row from top, the selected one highlighted
static void List(void) {
  unsigned char r;
  if (clip < top) top = clip;
  if (clip >= top + rows) top = clip - rows + 1;
  ModText(MOD_HEADER, 1, v->name);
  for (r = 0; r < rows; ++r) {
    Name(top + r);
    ModText(r, 1, text);
  }
  ModSelect(clip - top, 0, 0xFF);
  Footer();
}

// the clip on the view from frame cursor, or blank rows if it can't be drawn
static void View(void) {
  unsigned char i;
  Name(clip);
  ModSelect(0xFF, 0, 0);
  ModText(MOD_HEADER, 1, text);
  if (Open()) {
    Seek(cursor < frames ? cursor : 0);
    for (i = 0; i < rows; ++i) dirty[i] = 1;
    Draw();
  }
  else for (i = 0; i < rows; ++i) ModText(i, 0, "");
  Footer();
}

// the rows marked since the last time (Mark), and the footer
static void Changed(void) {
  Draw();
  Footer();
}

// the first run: the file, its clips and tiles; 1 if it can't be read (the host reports it)
static unsigned char First(void) {
  ModuleLoad load;
  load.block = FILE_BLOCK;
  load.blocks = FILE_BLOCKS;
  if (ModLoad(v->name, &load)) return 1;
  size = load.size;
  Read();
  Tiles();
  playing = 1;
  screen = clips == 1; // one clip: straight to the view
  return 0;
}

// st to PSRAM (to), or back
static void State(unsigned char to) {
  unsigned char i, *p = At(STATE, 0), *q = (unsigned char*)&st;
  if (screen == S_VIEW && to) cursor = frame;
  for (i = 0; i < sizeof(st); ++i) if (to) p[i] = q[i]; else q[i] = p[i];
}

static unsigned char Clips(unsigned char key) { // Up/Down's clip; 1 if it moved
  unsigned char was = clip;
  if (key == KEY_UP && clip) --clip;
  else if (key == KEY_DOWN && clip + 1 < clips) ++clip;
  return was != clip;
}

static unsigned char Now(void) { return (unsigned char)ModStat(MODULE_STAT_FRAMES); }

unsigned char ModuleMain(ViewContext* context) {
  unsigned char key, f;
  unsigned char last, now;
  v = context;
  rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  if (rows > 32) rows = 32;
  if (!v->records) { // (the host's 0 the first time)
    if (First()) return 1;
    v->records = 1;
  }
  else State(0);
  ModHideBox(); // the host's loading box, or (after the menu) its boxes' rows going back: then the tiles
  ModDraw();
  ModFrame();
  ModFrame();
  if (!clips) {
    ModBox(Str(S_ANIM_NONE));
    while (ModKey() != KEY_MENU);
    ModHideBox();
    State(1);
    return VIEW_MENU;
  }
  if (screen == S_VIEW) View();
  else List();
  last = Now();
  while (1) {
    key = ModKey(); // a frame each
    if (key == KEY_MENU) {
      State(1);
      return VIEW_MENU;
    }
    if (screen == S_LIST) {
      if (key == KEY_ENTER) {
        screen = S_VIEW;
        cursor = 0;
        playing = 1;
        View();
      }
      else if (Clips(key)) List();
      last = Now();
      continue;
    }
    if (key == KEY_BACKSPACE) {
      screen = S_LIST;
      List();
      continue;
    }
    if (Clips(key)) {
      cursor = 0;
      View();
    }
    if (Clip(clip)[C_BAD]) continue;
    if (key == KEY_ENTER) playing ^= 1;
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
      playing = 0;
      if (key == KEY_RIGHT) NextFrame();
      else Seek(frame ? frame - 1 : frames - 1);
      Changed();
    }
    now = Now();
    if (!playing || key == KEY_UP || key == KEY_DOWN) { last = now; continue; }
    if ((unsigned char)(now - last) < STEP) continue;
    for (f = 0; (unsigned char)(now - last) >= STEP && f < 8; ++f) { // behind: poses skipped, not slowed
      NextFrame();
      last += STEP;
    }
    if (f == 8) last = now; // (far behind: from now)
    Changed();
  }
}
