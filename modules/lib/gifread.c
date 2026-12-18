// A GIF read for the PNG editor (gifread.h).
#include "gifread.h"

#define X_PREFIX PNG_SCRATCH        // the LZW codes' prefixes, 2 bytes each (16 blocks)
#define X_SUFFIX (PNG_SCRATCH + 16) // their last characters (8 blocks)

unsigned char* gif_stack;
static unsigned int gif_at; // the file's bytes read
static unsigned char gif_clear[32]; // the palette indices some frame makes transparent, a bit each
static unsigned char gif_left, gif_bits, gif_ended; // the data sub-block's bytes left, acc's bits, its last read
static GitU32 gif_acc, gif_out, gif_pixels; // bits not used yet; the next row byte; pixels still to come
static unsigned int gif_col, gif_delay; // (the delay: the next frame's, from its graphic control)

static unsigned char GifIn(void) {
  ++gif_at;
  return PngIn();
}

static unsigned int GifWord(void) { // little-endian
  unsigned int w = GifIn();
  return w | (unsigned int)GifIn() << 8;
}

static void Skip(void) { // sub-blocks to past their terminator
  unsigned char n;
  while ((n = GifIn()) && !png_error) while (n--) GifIn();
}

static unsigned char Red(unsigned int index) { return *PngAt(PNG_PLTE, index + (index << 1)); }

// --- LZW -----------------------------------------------------------------------------------------

static unsigned char Data(void) { // the image data's next byte (0 past its end)
  if (!gif_left && (gif_ended || !(gif_left = GifIn()))) {
    gif_ended = 1;
    return 0;
  }
  --gif_left;
  return GifIn();
}

static unsigned int Code(unsigned char size) {
  unsigned int c;
  while (gif_bits < size) {
    gif_acc |= (GitU32)Data() << gif_bits;
    gif_bits += 8;
  }
  c = (unsigned int)gif_acc & ((1 << size) - 1);
  gif_acc >>= size;
  gif_bits -= size;
  return c;
}

static void GifOut(unsigned char v) { // a pixel into the frame's rows (each row's filter byte 0 first)
  if (!gif_pixels) return; // (past the image: dropped)
  if (!gif_col) {
    Window(s.rows_block + (unsigned int)(gif_out >> 9));
    WINDOW[(unsigned int)gif_out++ & 511] = 0;
  }
  Window(s.rows_block + (unsigned int)(gif_out >> 9));
  WINDOW[(unsigned int)gif_out++ & 511] = v;
  if (++gif_col == png.width) gif_col = 0;
  --gif_pixels;
}

// code c's string out (clear: the first code past the literals); its first character, or 0xFFFF if it's too long
static unsigned int Emit(unsigned int c, unsigned int clear) {
  unsigned int n = 0;
  unsigned char* p;
  while (c >= clear) { // (a table entry: clear and end codes are never in one)
    if (n == 1024) return 0xFFFF;
    gif_stack[n++] = *PngAt(X_SUFFIX, c);
    p = PngAt(X_PREFIX, c << 1);
    c = p[0] | (unsigned int)p[1] << 8;
  }
  GifOut((unsigned char)c);
  while (n) GifOut(gif_stack[--n]);
  return c;
}

static unsigned char Frame(unsigned char mcs) {
  unsigned int clear = 1 << mcs, next = clear + 2, c, old = 0xFFFF, first = 0;
  unsigned char size = mcs + 1, *p;
  gif_left = gif_bits = gif_ended = 0;
  gif_acc = 0;
  while (gif_pixels) {
    c = Code(size);
    if (png_error) return png_error;
    if (gif_ended || c == clear + 1) break;
    if (c == clear) {
      next = clear + 2;
      size = mcs + 1;
      old = 0xFFFF;
      continue;
    }
    if (old == 0xFFFF) {
      if (c > clear) return PNG_BAD;
      first = Emit(c, clear);
      old = c;
      continue;
    }
    if (c < next) first = Emit(c, clear);
    else if (c == next) { // the code being made: the last string and its first character
      first = Emit(old, clear);
      GifOut((unsigned char)first);
    }
    else return PNG_BAD;
    if (first == 0xFFFF) return PNG_BAD;
    if (next < 4096) {
      p = PngAt(X_PREFIX, next << 1);
      p[0] = (unsigned char)old;
      p[1] = old >> 8;
      *PngAt(X_SUFFIX, next) = (unsigned char)first;
      if (++next == (1u << size) && size < 12) ++size;
    }
    old = c;
  }
  if (!gif_ended) { // the data's rest
    while (gif_left) {
      --gif_left;
      GifIn();
    }
    Skip();
  }
  return png_error ? png_error : gif_pixels ? PNG_BAD : PNG_OK;
}

// --- The file ------------------------------------------------------------------------------------

unsigned char GifRead(void) {
  unsigned char flags, b, n, *e;
  unsigned int w, h, i, start, colours;
  GitU32 size, row;
  gif_at = gif_delay = 0;
  for (i = 0; i < 32; ++i) gif_clear[i] = 0;
  png_error = 0;
  if (GifIn() != 'G' || GifIn() != 'I' || GifIn() != 'F') return png_error ? png_error : PNG_BAD;
  for (i = 0; i < 3; ++i) GifIn(); // (87a, 89a)
  w = GifWord();
  h = GifWord();
  flags = GifIn();
  GifIn(); // (the background colour, the aspect)
  GifIn();
  if (png_error) return png_error;
  if (!w || !h) return PNG_BAD;
  if (w > PNG_MAX_SIDE || h > PNG_MAX_SIDE || !(flags & 0x80)) return PNG_UNSUPPORTED;
  colours = 2 << (flags & 7);
  for (i = 0; i < 768; ++i) {
    b = i < colours + (colours << 1) ? GifIn() : 0; // (first: it moves the window to the file)
    *PngAt(PNG_PLTE, i) = b;
  }
  png.width = w;
  png.height = h;
  png.depth = 8;
  png.type = PNG_GIF;
  png.bpp = 1;
  png.per = 0;
  png.stride = w;
  png.palette = colours;
  for (size = 0, row = (GitU32)w + 1, i = h; i; i >>= 1, row <<= 1) if (i & 1) size += row; // h * (w + 1)
  png.size = size;
  s.frame_blocks = (unsigned char)((size + 511) >> 9);
  while (1) {
    b = GifIn();
    if (png_error) return png_error;
    if (b == 0x3B) break; // the trailer
    if (b == 0x21) { // an extension: a graphic control's transparent index noted
      if (GifIn() == 0xF9) {
        if ((n = GifIn()) == 4) {
          flags = GifIn();
          gif_delay = GifWord();
          b = GifIn();
          if (flags & 1) gif_clear[b >> 3] |= 1 << (b & 7);
          n = 0;
        }
        while (n--) GifIn();
      }
      Skip(); // (the rest of its sub-blocks, its terminator)
      continue;
    }
    if (b != 0x2C) return PNG_BAD;
    if (GifWord() || GifWord() || GifWord() != w || GifWord() != h || (GifIn() & 0xC0)) return png_error ? png_error : PNG_UNSUPPORTED;
    if (s.frames == PNG_CHUNK_MAX - 1 || PngTimes(s.frames + 1, s.frame_blocks) > PNG_ROWS_BLOCKS) return PNG_TOO_BIG;
    start = gif_at;
    b = GifIn();
    if (b < 2 || b > 8) return png_error ? png_error : PNG_BAD;
    s.rows_block = PNG_ROWS + PngTimes(s.frames, s.frame_blocks);
    gif_out = gif_col = 0;
    gif_pixels = size - h;
    ModProgress(0);
    if ((n = Frame(b))) return n;
    e = PngAt(PNG_DELAYS, (unsigned int)s.frames << 1);
    e[0] = (unsigned char)gif_delay;
    e[1] = gif_delay >> 8;
    gif_delay = 0;
    e = PngAt(PNG_CHUNKS, (unsigned int)s.frames++ << 2);
    e[0] = (unsigned char)start;
    e[1] = start >> 8;
    e[2] = (unsigned char)gif_at;
    e[3] = gif_at >> 8;
  }
  if (!s.frames) return PNG_BAD;
  e = PngAt(PNG_CHUNKS, (unsigned int)s.frames << 2); // the file's end (past its trailer)
  e[0] = (unsigned char)gif_at;
  e[1] = gif_at >> 8;
  s.rows_block = PNG_ROWS;
  return PNG_OK;
}

void GifInks(void) {
  unsigned char shade, pass, d, found = 0;
  unsigned int i;
  for (shade = 0; shade < 4; ++shade)
    for (pass = 0; pass < 2 && !(found & (1 << shade)); ++pass) // (first: no frame's transparent)
      for (i = 0; i < png.palette; ++i)
        if (Red(i) >> 6 == shade && (pass || !(gif_clear[i >> 3] & (1 << (i & 7))))) {
          s.inks[shade] = (unsigned char)i;
          found |= 1 << shade;
          break;
        }
  for (shade = 0; shade < 4; ++shade) {
    for (d = 1; !(found & (1 << shade)) && d < 4; ++d) // none: the nearest shade's (of those the palette has)
      if (shade >= d && (found & (1 << (shade - d)))) {
        s.inks[shade] = s.inks[shade - d];
        found |= 1 << shade;
      }
      else if (shade + d < 4 && (found & (1 << (shade + d)))) {
        s.inks[shade] = s.inks[shade + d];
        found |= 1 << shade;
      }
    s.greys[shade] = Red(s.inks[shade]);
  }
}
