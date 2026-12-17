// modules/lib/png.c natively (tests/test_png.py drives it): decodes one PNG and prints what the
// device would see, for the script to compare with PIL and img2rgbds.py's gb_encode:
//   OK <width> <height> <type> <depth> <palette entries>   (or ERR <code>)
//   S <each pixel's sample as 2 hex digits; grey + alpha: grey then alpha>
//   T <the Game Boy tiles of the image's 8x8 cells, row by row, 16 bytes each>
//   P <each cell's palette: its most common index / 4, the lowest on ties> (indexed only)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../modules/lib/png.h"

#define FILE_LIMIT (1 << 20)
static unsigned char file[FILE_LIMIT], rows[PNG_MAX_SIDE * (1 + 4 * PNG_MAX_SIDE)];
static size_t file_size, file_at;
static GitU32 produced;

GitInflateTables git_inflate_tables;

unsigned char PngIn(void) {
  if (file_at < file_size) return file[file_at++];
  png_error = PNG_TRUNCATED;
  return 0;
}
unsigned char PngOther(const unsigned char* type, GitU16 length) { return 0; }
void GitOutByte(unsigned char byte) {
  if (produced >= png.size) {
    png_error = git_inflate_error = PNG_TOO_BIG;
    return;
  }
  rows[produced++] = byte;
}
unsigned char GitOutBack(unsigned int distance) { return rows[produced - distance]; }

int main(int argc, char** argv) {
  FILE* f;
  unsigned char result, *row, zeros[4 + 4 * PNG_MAX_SIDE] = {0}, cur[4 + 4 * PNG_MAX_SIDE] = {0}, above[4 + 4 * PNG_MAX_SIDE] = {0}, line[2], count[8], best;
  GitU16 x, y, cx, cy, i, stride;
  if (argc != 2 || !(f = fopen(argv[1], "rb"))) return 2;
  file_size = fread(file, 1, FILE_LIMIT, f);
  fclose(f);
  result = PngDecode();
  stride = 1 + png.stride;
  for (y = 0; !result && y < png.height; ++y) { // (each row with 4 zeros before it, for the left pixel)
    memcpy(cur + 4, rows + y * stride + 1, png.stride);
    result = PngUnfilter(rows[y * stride], cur + 4, y ? above + 4 : zeros + 4, png.stride);
    memcpy(rows + y * stride + 1, cur + 4, png.stride);
    rows[y * stride] = 0;
    memcpy(above + 4, cur + 4, png.stride);
  }
  if (result) {
    printf("ERR %u\n", result);
    return 0;
  }
  printf("OK %u %u %u %u %u\nS ", png.width, png.height, png.type, png.depth, png.palette);
  for (y = 0; y < png.height; ++y) {
    row = rows + y * stride + 1;
    for (x = 0; x < png.width; ++x) {
      printf("%02x", PngSample(row, x));
      if (png.depth == 8) for (i = 1; i < png.bpp; ++i) printf("%02x", row[png.bpp * x + i]); // (the other channels)
    }
  }
  printf("\nT ");
  for (cy = 0; cy + 8 <= png.height; cy += 8)
    for (cx = 0; cx + 8 <= png.width; cx += 8)
      for (y = 0; y < 8; ++y) {
        PngTileLine(rows + (cy + y) * stride + 1, cx, line);
        printf("%02x%02x", line[0], line[1]);
      }
  printf("\n");
  if (png.type != PNG_INDEXED) return 0;
  printf("P ");
  for (cy = 0; cy + 8 <= png.height; cy += 8)
    for (cx = 0; cx + 8 <= png.width; cx += 8) {
      memset(count, 0, sizeof(count));
      for (y = 0; y < 8; ++y)
        for (x = 0; x < 8; ++x) ++count[PngSample(rows + (cy + y) * stride + 1, cx + x) >> 2 & 7];
      for (best = 0, i = 1; i < 8; ++i) if (count[i] > count[best]) best = (unsigned char)i;
      printf("%u", best);
    }
  printf("\n");
  return 0;
}
