// PNG reading (png.h; PngSample is pngpix.c's, CRC-32 pngcrc.c's). Chunks are read a byte at a time through the caller's PngIn; each chunk's CRC
// is checked. The IDAT chunks feed the inflater as one stream (GitInByte steps over their boundaries).
#include "png.h"

unsigned char png_error;
GitU32 png_offset;

static unsigned char type[4]; // the chunk's
static GitU16 left;           // its bytes not read yet
static unsigned char state;   // what's been read
#define SEEN_IHDR 1
#define SEEN_IDAT 2

// --- Chunks --------------------------------------------------------------------------------------

static unsigned char In(void) {
  ++png_offset;
  return PngIn();
}

unsigned char PngByte(void) {
  unsigned char b;
  if (!left) return 0; // (never past the chunk: its CRC comes next)
  --left;
  b = In();
  PngCrc(b);
  return b;
}

static GitU32 Word(void) { // big-endian, the bytes through PngByte (in the chunk's CRC)
  GitU32 w = 0;
  unsigned char i;
  for (i = 0; i < 4; ++i) w = w << 8 | PngByte();
  return w;
}

// the next chunk's length and type: 0, or why not (its length kept to 16 bits: no file here is that big)
static unsigned char Header(void) {
  unsigned char i, high = In() | In();
  left = (GitU16)In() << 8;
  left |= In();
  if (png_error) return png_error;
  if (high) return PNG_UNSUPPORTED;
  png_crc = PNG_CRC_START;
  for (i = 0; i < 4; ++i) {
    type[i] = In();
    PngCrc(type[i]);
  }
  return png_error;
}

// the rest of the chunk skipped, then its CRC: 0 if it matches
static unsigned char End(void) {
  GitU32 want = 0, got;
  unsigned char i;
  while (left && !png_error) PngByte();
  got = ~png_crc;
  for (i = 0; i < 4; ++i) want = want << 8 | In();
  if (png_error) return png_error;
  return want == got ? PNG_OK : PNG_BAD;
}

static unsigned char Is(const char* name) {
  unsigned char i;
  for (i = 0; i < 4; ++i) if (type[i] != (unsigned char)name[i]) return 0;
  return 1;
}

static unsigned char Ihdr(void) {
  GitU32 w, h;
  unsigned char bits, shift, compression, filter, interlace;
  GitU16 n;
  if (left != 13) return PNG_BAD;
  w = Word();
  h = Word();
  png.depth = PngByte();
  png.type = PngByte();
  compression = PngByte();
  filter = PngByte();
  interlace = PngByte();
  if (png_error) return png_error;
  if (!w || !h || compression || filter || interlace > 1) return PNG_BAD;
  if (w > PNG_MAX_SIDE || h > PNG_MAX_SIDE || interlace) return PNG_UNSUPPORTED;
  png.width = (GitU16)w;
  png.height = (GitU16)h;
  bits = png.depth;
  if (png.type == PNG_GREY || png.type == PNG_INDEXED) {
    if (bits != 1 && bits != 2 && bits != 4 && bits != 8 && (bits != 16 || png.type == PNG_INDEXED)) return PNG_BAD;
  }
  else if (png.type == PNG_GREY_ALPHA || png.type == PNG_RGB || png.type == PNG_RGBA) {
    if (bits != 8 && bits != 16) return PNG_BAD;
    bits = png.type == PNG_GREY_ALPHA ? 16 : png.type == PNG_RGB ? 24 : 32; // (at 8 bits)
  }
  else return PNG_BAD;
  if (png.depth == 16) return PNG_UNSUPPORTED;
  png.bpp = bits < 8 ? 1 : bits >> 3;
  for (shift = 0; (1 << shift) != png.depth; ++shift);
  png.per = 3 - shift; // (8 bits: 0)
  for (n = bits, w = png.width, h = 0; n; n >>= 1, w <<= 1) if (n & 1) h += w; // the row's bits
  png.stride = (GitU16)((h + 7) >> 3);
  png.size = 0; // height * (1 + stride), shifted and added
  for (n = png.height, w = (GitU32)png.stride + 1; n; n >>= 1, w <<= 1) if (n & 1) png.size += w;
  png.palette = 0;
  return PNG_OK;
}

static unsigned char Plte(void) {
  GitU16 n = left, entries = 0;
  if (!(png.type & 2) || state & SEEN_IDAT || png.palette) return PNG_BAD; // (greys mustn't have one)
  if (png.type != PNG_INDEXED) return PNG_OK; // RGB's suggested palette: kept for saving, not used
  while (n >= 3) { n -= 3; ++entries; }
  if (n || !entries || entries > 256 || entries > (1 << png.depth)) return PNG_BAD;
  png.palette = entries;
  return PNG_OK;
}

// --- The image data ------------------------------------------------------------------------------

// the inflater's input: the IDAT chunks' data, one chunk after another
unsigned char GitInByte(void) {
  while (!left) {
    if (End() || Header() || !Is("IDAT")) { // (the stream goes on past the last IDAT)
      git_inflate_error = png_error ? png_error : PNG_BAD;
      left = 0;
      return 0;
    }
  }
  return PngByte();
}

static unsigned char Idat(void) {
  GitU32 size;
  unsigned char result;
  if (state & SEEN_IDAT || (png.type == PNG_INDEXED && !png.palette)) return PNG_BAD;
  state |= SEEN_IDAT;
  result = GitInflate(&size);
  if (png_error) return png_error; // (the inflater's reason may be the caller's)
  if (result) return result == GIT_INFLATE_CHECK ? PNG_BAD : result;
  return size == png.size ? PNG_OK : PNG_BAD; // (GitOutByte stops more)
}

unsigned char PngDecode(void) {
  static const unsigned char signature[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
  unsigned char i, result;
  png_error = 0;
  png_offset = 0;
  state = 0;
  left = 0;
  for (i = 0; i < 8; ++i) if (In() != signature[i]) return png_error ? png_error : PNG_BAD;
  while (1) {
    if ((result = Header())) return result;
    if (!(state & SEEN_IHDR)) {
      if (!Is("IHDR")) return PNG_BAD;
      result = Ihdr();
      state = SEEN_IHDR;
    }
    else if (Is("IHDR")) return PNG_BAD;
    else if (Is("IDAT")) result = Idat();
    else if (Is("IEND")) {
      if (!(state & SEEN_IDAT) || left) return PNG_BAD;
      return End();
    }
    else {
      result = PNG_OK;
      if (Is("PLTE")) result = Plte();
      else if (!(type[0] & 0x20)) result = PNG_UNSUPPORTED; // a critical chunk this doesn't know
      if (!result) result = PngOther(type, left);
    }
    if (result) return result;
    if (png_error) return png_error;
    if ((result = End())) return result;
  }
}

// --- Filters -------------------------------------------------------------------------------------

unsigned char PngUnfilter(unsigned char filter, unsigned char* row, const unsigned char* prev, GitU16 n) {
  const unsigned char *left = row - png.bpp, *up_left = prev - png.bpp;
  unsigned char a, b, c;
  GitU16 i;
  int pa, pb, pc;
  if (filter > 4) return PNG_BAD;
  if (!filter) return PNG_OK;
  for (i = 0; i < n; ++i) {
    a = left[i];
    b = prev[i];
    if (filter == 1) row[i] += a;
    else if (filter == 2) row[i] += b;
    else if (filter == 3) row[i] += (unsigned char)(((GitU16)a + b) >> 1);
    else { // Paeth: whichever of left, up and up-left is nearest left + up - up-left (in that order on ties)
      c = up_left[i];
      pa = (int)b - c;
      pb = (int)a - c;
      pc = pa + pb;
      if (pa < 0) pa = -pa;
      if (pb < 0) pb = -pb;
      if (pc < 0) pc = -pc;
      row[i] += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
    }
  }
  return PNG_OK;
}

// --- Tiles ---------------------------------------------------------------------------------------

void PngTileLine(const unsigned char* row, GitU16 x, unsigned char* out) {
  unsigned char i, colour, lo = 0, hi = 0, sample;
  for (i = 0; i < 8; ++i) {
    sample = PngSample(row, x + i);
    colour = 3 - PngShade(sample);
    lo = lo << 1 | (colour & 1);
    hi = hi << 1 | colour >> 1;
  }
  out[0] = lo;
  out[1] = hi;
}
