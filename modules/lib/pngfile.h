#ifndef FATPAK_MODULE_PNGFILE_H
#define FATPAK_MODULE_PNGFILE_H
// The PNG editor's saving (pngdoc.h): FILE > SAVE and SAVE AS write the image to <name>.tmp beside it (the
// module's PngWrite), then the image is renamed <name>.bak, the .tmp renamed to it and the .bak removed; a save
// that fails leaves the image as it was. SAVE AS saves under MAP_SAVE_NAME, and from then on the image is that
// file. A box says how it went; with the menu's leave (PNGTOOL.MOD's SAVE) it returns 0 once saved, for the
// host to carry the choice out. PNGSAVE.MOD's (a PNG) and GIFSAVE.MOD's (a GIF).
#include "pngdoc.h"
#include "stream.h"
#include "text.h"

#define SAVE_BUFFER 400 // the writes' bytes (the stream's buffer is the host's scratch WRAM)
extern ModuleStream* st;
extern unsigned char *save_buffer, save_result; // save_result: the first write's error (0xFF: the card's full)
extern unsigned int save_fill;

void SaveFlush(void); // the buffer written
void SaveOut(unsigned char b);
void SaveBox(unsigned int id); // a box until a key

void PngWrite(void); // the module's: the image's file through SaveOut
// the module's ModuleMain: gif, a run for a GIF instead (PNGSAVE.MOD's: GIFSAVE.MOD), or 0
unsigned char PngSaveMain(MapContext* context, unsigned char gif);
#endif
