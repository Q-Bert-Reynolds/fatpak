// Runs the PNG editor's modules that need no screen, PNGLOAD.MOD, PNGSAVE.MOD, GIFSAVE.MOD, PNGEXP.MOD and PNGDO.MOD,
// and GIFPLAY.MOD drawing nothing (modules/pngload.c, pngsave.c, pngexp.c, pngdo.c, gifplay.c, lib/png*.c), on a PC:
// tests/test_png_doc.py. do 17 on a GIF plays it, then right and Select: the next frame, to edit.
// usage: png_host dir name step..., a step one of load, revert, save, saveas NEWNAME, rebuild; cursor X Y (the
// cell PNGDO.MOD's edits change); undo, redo, delete, do N (PngState.request N: PNG_DO_*); paint X Y C
// (pixel X, Y to colour C as PNGEDIT.MOD's pencil, an undo step); keys N K... (the next do 17's keys for GIFPLAY.MOD);
// rows FILE, cells FILE (the image's
// unfiltered rows; the cells' tile numbers, palettes, then the tiles).
// Each step runs its module on the same context and PSRAM, then the ones it asks for (MAP_RUN), until it asks
// for a view (PNGVIEW.MOD, PNGEDIT.MOD...), as the browser's ViewMap would. Prints a line a step: "<step>
// status <module status> run <its next> error <PngState.error> box <the last box's text>", and at the end
// the state: "w h type depth palette cols rows tiles undos redos dirty frame frames".
// ModStream as tests/map_doc_host.c's: paths under $PNGDOC_ROOT; PNGDOC_FAIL_WRITE=n, PNGDOC_SHORT_WRITE=n,
// PNGDOC_FAIL_RENAME=n; PNGDOC_LARGE=1: a large file is open.
#include "png_host_int.h" // (16-bit ints, like the modules')
#include "../modules/lib/pngdoc.h"
#include "../modules/lib/stream.h"
#undef int

static unsigned char psram[16 << 20];
static unsigned char window_buf[512]; // one window, as the device's $BE00
static unsigned long window_at;
unsigned char* psram_window = window_buf;
static void psram_flush(void) { memcpy(psram + window_at, window_buf, 512); }
void psram_select(unsigned short block) {
  psram_flush();
  window_at = (unsigned long)block * 512;
  memcpy(window_buf, psram + window_at, 512);
}

static char base[1024];
static char box[256];
static jmp_buf abort_to;
static unsigned char abort_result;

void ModBox(const char* text) { snprintf(box, sizeof(box), "%s", text); }
void ModHideBox(void) {}
void ModProgress(const char* text) { (void)text; }
void ModText(unsigned char row, unsigned char col, const char* text) { (void)row; (void)col; (void)text; }
static unsigned char keys[8], key_at, key_count; // the keys queued (GIFPLAY.MOD's), else 1 (a box's)
unsigned char ModKey(void) { return key_at < key_count ? keys[key_at++] : 1; }
// lib/pngshow.c's screen (GIFPLAY.MOD's): nothing drawn
unsigned char host_vbk, host_bgp, host_sprite[4];
void ModDraw(void) {}
unsigned char ModFrame(void) { return 0; }
unsigned char ModBackground(unsigned char mode, unsigned short scroll) { (void)mode; (void)scroll; return 0; }
void VPut(unsigned char* to, unsigned char value) { (void)to; (void)value; }
void VTile(unsigned char* to, const unsigned char* from) { (void)to; (void)from; }
void LoadPalettes(const unsigned char* colors) { (void)colors; }
void ModAbort(unsigned char result) { abort_result = result; longjmp(abort_to, 1); }
static unsigned char large_open; // PNGDOC_LARGE=1: a large file is open (MODULE_STAT_LARGE)
unsigned long ModStat(unsigned char which) { return which == MODULE_STAT_LARGE ? (unsigned long)&large_open : 0; }
char* ModString(char* dest, unsigned short id) { return dest + sprintf(dest, "#%u", id); }

unsigned char ModLoad(const char* name, ModuleLoad* load) {
  char full[2048];
  FILE* f;
  long size;
  snprintf(full, sizeof(full), "%s/%s", base, name);
  if (!(f = fopen(full, "rb"))) return 1;
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  load->size = size;
  if ((size + 511) / 512 > load->blocks) {
    fclose(f);
    return 2;
  }
  psram_flush();
  if (fread(psram + (unsigned long)load->block * 512, 1, size, f) != (size_t)size) {}
  memcpy(window_buf, psram + window_at, 512);
  fclose(f);
  return 0;
}

static unsigned char scratch[512];
static int writes, renames;
static int Env(const char* name) { const char* v = getenv(name); return v ? atoi(v) : 0; }
static const char* Local(const char* path) {
  static char full[2048];
  snprintf(full, sizeof(full), "%s%s", getenv("PNGDOC_ROOT") ? getenv("PNGDOC_ROOT") : "", path);
  return full;
}
unsigned char ModStream(unsigned char op, void* stream) {
  ModuleStream* s = stream;
  FILE* f;
  memcpy(&f, s->handle, sizeof(f));
  switch (op) {
    case STREAM_READ_OPEN: case STREAM_APPEND_OPEN: case STREAM_REPLACE_OPEN:
      if (!(f = fopen(Local(s->data), op == 0 ? "rb" : op == 1 ? "ab" : "wb"))) return 4;
      memcpy(s->handle, &f, sizeof(f));
      return 0;
    case STREAM_WRITE: {
      unsigned short n = s->count;
      ++writes;
      if (Env("PNGDOC_FAIL_WRITE") == writes) return 1;
      if (Env("PNGDOC_SHORT_WRITE") == writes) n /= 2;
      s->done = (unsigned short)fwrite(s->data, 1, n, f);
      return 0;
    }
    case STREAM_CLOSE:
      fclose(f);
      return 0;
    case STREAM_SCRATCH:
      *(unsigned char**)stream = scratch;
      return 0;
    case STREAM_UNLINK:
      return remove(Local(s->data)) ? 4 : 0;
    case STREAM_RENAME: {
      const char* to;
      char from[2048];
      struct stat st;
      memcpy(&to, s->handle, sizeof(to));
      ++renames;
      if (Env("PNGDOC_FAIL_RENAME") == renames) return 1;
      snprintf(from, sizeof(from), "%s", Local(s->data));
      if (stat(from, &st)) return 4;
      if (!stat(Local(to), &st)) return 8;
      return rename(from, Local(to)) ? 1 : 0;
    }
  }
  return 19;
}

unsigned char PngLoadMain(MapContext* c);
unsigned char PngSaveModule(MapContext* c);
unsigned char GifSaveModule(MapContext* c);
void PngWritePng(void);
void PngWriteGif(void);
void PngWrite(void) { // (each saving module's own: pngsave.c's, gifsave.c's, built here as these)
  if (png.type == PNG_GIF) PngWriteGif();
  else PngWritePng();
}
unsigned char PngExpMain(MapContext* c);
unsigned char PngDoMain(MapContext* c);
unsigned char GifPlayMain(MapContext* c);

static PngState* State(void) {
  psram_flush();
  return (PngState*)(psram + (unsigned long)PNG_STATE * 512);
}

static void Dump(const char* path, unsigned short block, unsigned long size) {
  FILE* f = fopen(path, "wb");
  psram_flush();
  fwrite(psram + (unsigned long)block * 512, 1, size, f);
  fclose(f);
}

// pixel x, y of the image to colour c, as PNGEDIT.MOD's pencil: its cell an undo step
static void Paint(unsigned short x, unsigned short y, unsigned char c) {
  unsigned short pixels[64];
  unsigned char cx = x >> 3, cy = y >> 3, i = (y & 7) << 3 | (x & 7);
  PngBegin(m); // (s, png from PSRAM)
  PngCell(cx, cy, pixels, 0);
  pixels[i] = PngPaint(pixels[i], PngPalette(pixels), c);
  PngPush(cx, cy, 0);
  PngCell(cx, cy, pixels, 1);
  PngRefresh(cx, cy);
  PngKeep();
}

int main(int argc, char** argv) {
  static MapContext c;
  static char name[256];
  int i;
  if (argc < 4) {
    fprintf(stderr, "usage: png_host dir name step...\n");
    return 2;
  }
  snprintf(base, sizeof(base), "%s%s", getenv("PNGDOC_ROOT") ? getenv("PNGDOC_ROOT") : "", argv[1]);
  snprintf(name, sizeof(name), "%s", argv[2]);
  c.dir = argv[1];
  c.name = name;
  large_open = (unsigned char)Env("PNGDOC_LARGE");
  for (i = 3; i < argc; ++i) {
    unsigned char status = 0;
    const char* step = argv[i];
    PngState* st = State();
    box[0] = 0;
    if (!strcmp(step, "load") || !strcmp(step, "revert")) {
      c.state = step[0] == 'l' ? MAP_NEW : MAP_REVERT;
      c.run = MAP_PNG_LOAD;
    }
    else if (!strcmp(step, "save")) { c.state = MAP_SAVE; c.run = MAP_PNG_SAVE; }
    else if (!strcmp(step, "saveas")) {
      snprintf(MAP_SAVE_NAME(&c), 65, "%s", argv[++i]);
      c.state = MAP_SAVE_AS;
      c.run = MAP_PNG_SAVE;
    }
    else if (!strcmp(step, "rebuild")) { c.state = MAP_REBUILD; c.run = MAP_PNG_EXPORT; }
    else if (!strcmp(step, "cursor")) {
      st->x = (unsigned char)atoi(argv[++i]);
      st->y = (unsigned char)atoi(argv[++i]);
      memcpy(window_buf, psram + window_at, 512); // (the window's copy too)
      continue;
    }
    else if (!strcmp(step, "paint")) {
      unsigned short x = atoi(argv[i + 1]), y = atoi(argv[i + 2]);
      unsigned char col = atoi(argv[i + 3]);
      i += 3;
      m = &c;
      Paint(x, y, col);
      continue;
    }
    else if (!strcmp(step, "keys")) { // the next do 17's keys for GIFPLAY.MOD, KEY_* numbers, up to 8 (then a box's)
      unsigned char k;
      key_at = key_count = 0;
      for (k = (unsigned char)atoi(argv[++i]); k; --k) keys[key_count++] = (unsigned char)atoi(argv[++i]);
      continue;
    }
    else if (!strcmp(step, "rows")) { Dump(argv[++i], st->rows_block, st->rows_size); continue; }
    else if (!strcmp(step, "cells")) {
      FILE* f = fopen(argv[++i], "wb");
      unsigned short n = st->rows * st->cols;
      psram_flush();
      fwrite(psram + (unsigned long)PNG_MAP * 512, 1, n, f);
      fwrite(psram + (unsigned long)PNG_ATTR * 512, 1, n, f);
      fwrite(psram + (unsigned long)PNG_TILES * 512, 1, st->tiles * 16, f);
      fclose(f);
      continue;
    }
    else {
      unsigned char ask = !strcmp(step, "undo") ? PNG_ASK_UNDO : !strcmp(step, "redo") ? PNG_ASK_REDO :
                          !strcmp(step, "delete") ? PNG_ASK_DELETE : !strcmp(step, "do") ? atoi(argv[++i]) : 0;
      if (!ask) {
        fprintf(stderr, "unknown step %s\n", step);
        return 2;
      }
      st->request = ask;
      st->panel = 0;
      if (ask == PNG_DO_PALETTE && st->info.type == PNG_GIF && !key_count) { // GIFPLAY.MOD: right (paused, the next frame), Select
        keys[0] = KEY_RIGHT;
        keys[1] = KEY_INFO;
        key_count = 2;
        key_at = 0;
      }
      c.state = MAP_RESUME;
      c.run = MAP_PNG_DO;
    }
    memcpy(window_buf, psram + window_at, 512); // (the harness wrote PSRAM itself)
    while (1) {
      unsigned char run = c.run;
      if (run != MAP_PNG_LOAD && run != MAP_PNG_SAVE && run != MAP_PNG_EXPORT && run != MAP_PNG_DO && run != MAP_GIF_SAVE && run != MAP_GIF_PLAY) break;
      if (setjmp(abort_to)) status = abort_result;
      else status = run == MAP_PNG_LOAD ? PngLoadMain(&c) : run == MAP_PNG_SAVE ? PngSaveModule(&c) : run == MAP_GIF_SAVE ? GifSaveModule(&c) :
                    run == MAP_PNG_EXPORT ? PngExpMain(&c) : run == MAP_GIF_PLAY ? GifPlayMain(&c) : PngDoMain(&c);
      if (status != MAP_RUN) break;
    }
    key_at = key_count = 0;
    st = State();
    printf("%s status %u run %u error %u box %s\n", step, status, c.run, st->error, box);
    st->error = 0; // (PNGVIEW.MOD's to show)
    memcpy(window_buf, psram + window_at, 512);
  }
  {
    PngState* st = State();
    printf("state %u %u %u %u %u %u %u %u %u %u %u %u %u\n", st->info.width, st->info.height, st->info.type, st->info.depth,
           st->info.palette, st->cols, st->rows, st->tiles, st->undos, st->redos, c.dirty, st->frame, st->frames);
  }
  return 0;
}
