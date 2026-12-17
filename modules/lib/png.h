// PNG reading (notes/IMAGE_VIEWER.md): the chunks, CRC-32, the IDAT data through GIT.MOD's inflater
// (modules/git/git_inflate.c) and the scanline filters; and the pixels as img2rgbds.py reads them.
// Greyscale (1/2/4/8 bits), indexed (1/2/4/8), grey + alpha, RGB and RGBA (8), not interlaced, up to 256 a side.
// No multiplication, division or pointers to functions (module constraints); the caller supplies the
// file's bytes and keeps the rows, so the same code runs on the device (PSRAM) and natively (tests/test_png.c).
#ifndef FATPAK_MODULE_PNG_H
#define FATPAK_MODULE_PNG_H
#include "../git/git_inflate.h"

#define PNG_OK 0
#define PNG_BAD 1          // not a PNG, or damaged: a CRC, a chunk out of place, the wrong amount of data
#define PNG_TRUNCATED 3    // the file ended early (the caller's PngIn sets it)
#define PNG_UNSUPPORTED 4  // a PNG this doesn't read: interlaced, 16 bits, over 256 a side, an unknown critical chunk
#define PNG_TOO_BIG 5      // the caller's to set: more rows than it keeps
// The caller's own reasons to stop are 6 and up (set png_error, or return them from PngOther).

#define PNG_GREY 0 // colour types
#define PNG_INDEXED 3
#define PNG_GREY_ALPHA 4
#define PNG_RGB 2
#define PNG_RGBA 6
#define PNG_GIF 8 // (not PNG's: the editor's for a GIF's frames, lib/pngdoc.h; a byte a pixel, its palette index)
#define PNG_MAX_SIDE 256

typedef struct {
  GitU16 width, height;
  unsigned char depth, type; // bits a sample, colour type
  unsigned char bpp;         // bytes a pixel for the filters (1 under 8 bits): 1 to 4
  unsigned char per;         // pixels a byte: 1 << per (8 bits: 0)
  GitU16 stride;             // a row's bytes after its filter byte
  GitU16 palette;            // PLTE's entries (0 before it)
  GitU32 size;               // the inflated data: height rows of 1 + stride bytes
} PngInfo;
extern PngInfo png;
extern unsigned char png_error; // set by the caller's functions to stop: PngDecode returns it at its next check
extern GitU32 png_offset;      // the file's bytes read so far (a chunk's start: png_offset - 8 in PngOther)

// Provided by the caller:
unsigned char PngIn(void); // the file's next byte (past its end: set png_error = PNG_TRUNCATED)
// A chunk but IHDR, IDAT and IEND (PLTE: png.palette set; an unknown critical chunk never comes here): read
// any of its length bytes through PngByte, the rest are skipped. 0, or a reason to stop.
unsigned char PngOther(const unsigned char* type, GitU16 length);
// and git_inflate.h's GitOutByte and GitOutBack, which store and read back the rows as inflated (png.size
// bytes in all: GitOutByte sets png_error = PNG_TOO_BIG past what the caller keeps)

unsigned char PngByte(void); // PngOther's: the chunk's next byte
// The file through IEND: the rows inflated, still filtered. PNG_OK or why it stopped.
unsigned char PngDecode(void);
// n bytes of a row (all or part of it) unfiltered in place with filter (the row's filter byte); prev the
// same bytes of the row above, unfiltered (zeros for the first row). The png.bpp bytes before row and prev
// are read as the pixel to the left: the row's (unfiltered) and the row above's, zeros at the row's start.
// PNG_BAD for an unknown filter.
unsigned char PngUnfilter(unsigned char filter, unsigned char* row, const unsigned char* prev, GitU16 n);

// CRC-32 (PNG's, zlib's): png_crc = PNG_CRC_START, PngCrc each byte, the CRC is ~png_crc.
#define PNG_CRC_START 0xFFFFFFFFUL
extern GitU32 png_crc;
void PngCrc(unsigned char byte);

// The pixels of an unfiltered row (past its filter byte), as img2rgbds.py's gb_encode reads them:
// the index, or the grey scaled to 0-255 (grey + alpha: its grey; RGB, RGBA: its red, img2rgbds.py's px[0])
unsigned char PngSample(const unsigned char* row, GitU16 x);
#define PngShade(sample) (png.type == PNG_INDEXED ? (sample) & 3 : (sample) >> 6) // 0 dark - 3 light
// x's 8 pixels as a Game Boy tile's line (colour 3 - shade): its two bytes into out
void PngTileLine(const unsigned char* row, GitU16 x, unsigned char* out);
#endif
