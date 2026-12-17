// The PNG editor's saving (pngfile.h): PNGSAVE.MOD's and GIFSAVE.MOD's.
#include "pngfile.h"

ModuleStream* st;
unsigned char *save_buffer, save_result;
unsigned int save_fill;

void SaveFlush(void) {
  if (save_fill && !save_result) {
    st->data = (const char*)save_buffer;
    st->count = save_fill;
    if (!(save_result = ModStream(STREAM_WRITE, st)) && st->done != save_fill) save_result = 0xFF; // the card's full
  }
  save_fill = 0;
}

void SaveOut(unsigned char b) {
  save_buffer[save_fill++] = b;
  if (save_fill == SAVE_BUFFER) SaveFlush();
}

// --- The file ------------------------------------------------------------------------------------

// dir/name and the extension (or none) into the save_buffer at offset; that place
static char* Path(unsigned int offset, const char* name, const char* ext) {
  char* d = PutText((char*)save_buffer + offset, m->dir);
  *d++ = '/';
  d = PutText(d, name);
  if (ext) d = PutText(d, ext);
  *d = 0;
  return (char*)save_buffer + offset;
}

static unsigned char Stream(unsigned char op) {
  unsigned char r = ModStream(op, st);
  return r;
}

// the .tmp written (PngWrite), then put in the image's place
static void Save(const char* target) {
  unsigned char closed;
  char *tmp, *bak, *png_path;
  save_result = 0;
  save_fill = 0;
  st->data = Path(0, target, ".tmp");
  if ((save_result = Stream(STREAM_REPLACE_OPEN))) return;
  PngWrite();
  SaveFlush();
  closed = Stream(STREAM_CLOSE);
  if (!save_result) save_result = closed;
  tmp = Path(0, target, ".tmp");
  if (save_result) {
    st->data = tmp;
    Stream(STREAM_UNLINK);
    return;
  }
  bak = Path(140, target, ".bak");
  png_path = Path(280, target, 0);
  st->data = bak;
  Stream(STREAM_UNLINK); // (an old one)
  st->data = png_path;
  StreamRenameTo(st, bak);
  if ((closed = Stream(STREAM_RENAME)) && closed != 4) { // (4: no PNG there yet, SAVE AS's)
    save_result = closed;
    return;
  }
  st->data = tmp;
  StreamRenameTo(st, png_path);
  if ((save_result = Stream(STREAM_RENAME))) { // the PNG back
    st->data = bak;
    StreamRenameTo(st, png_path);
    Stream(STREAM_RENAME);
    return;
  }
  st->data = bak;
  Stream(STREAM_UNLINK);
}

void SaveBox(unsigned int id) { // a box until a key
  ModBox(Str(id));
  while (!ModKey());
  ModHideBox();
}

unsigned char PngSaveMain(MapContext* context, unsigned char gif) {
  ModuleStream* scratch;
  unsigned char as, leave;
  const char *target, *a, *b;
  char* d;
  PngBegin(context);
  if (gif && png.type == PNG_GIF) { // (m->state's SAVE or SAVE AS for it)
    m->run = gif;
    return MAP_RUN;
  }
  as = m->state == MAP_SAVE_AS;
  m->state = MAP_RESUME;
  m->kept = 0;
  leave = m->leave; // (PNGTOOL.MOD's SAVE when leaving: gone if it saved, else kept on)
  m->leave = 0;
  if (s.magic != PNG_MAGIC) return PngView();
  ModStream(STREAM_SCRATCH, &scratch); // (the handle and data in the host's scratch: WRAM)
  st = scratch;
  save_buffer = (unsigned char*)(st + 1);
  target = as ? (const char*)MAP_SAVE_NAME(m) : (const char*)m->name;
  for (a = target, b = m->name; *a && *a == *b; ++a, ++b);
  if (*a == *b) as = 0; // (SAVE AS its own name: SAVE)
  ModBox(Str(S_PNG_SAVING));
  Save(target);
  ModHideBox();
  if (save_result) {
    SaveBox(save_result == 0xFF ? S_DISK_FULL : S_SD_ERROR);
    return PngView();
  }
  if (as) for (a = target, d = (char*)m->name; (*d++ = *a++) != 0;); // from now on the image is that file
  m->dirty = 0;
  SaveBox(S_SAVED);
  if (leave) {
    m->leave = leave;
    return 0; // (the host carries the menu's choice out)
  }
  return PngView();
}
