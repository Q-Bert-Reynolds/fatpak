#ifndef FATPAK_MODULE_GIFREAD_H
#define FATPAK_MODULE_GIFREAD_H
// A GIF read for the PNG editor (pngdoc.h): PNGLOAD.MOD's. Its bytes through png.h's PngIn (from the file's
// start); png set for its frames (PNG_GIF, 8 bits, a byte a pixel), PNG_PLTE its global palette (zeros past
// it), each frame's indices decoded (LZW) into its rows from PNG_ROWS + frame * s.frame_blocks, PNG_CHUNKS each
// frame's image data in the file (start, end), then the file's end (past the trailer), PNG_DELAYS each frame's
// delay. Every frame must be the whole image with the global palette, not
// interlaced: else PNG_UNSUPPORTED (no reference GIF is otherwise).
#include "pngdoc.h"

extern unsigned char* gif_stack; // the module's: 1024 bytes (an LZW string's characters, its last first)
unsigned char GifRead(void); // PNG_OK or why not (png.h's codes); s.rows_block frame 0's
void GifInks(void); // s.inks and s.greys: the first palette index of each shade (one no frame's transparent
                    // if there's one; none of a shade: the nearest shade's)
#endif
