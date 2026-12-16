// Runs MAPLOAD.MOD, MAPIMG.MOD, MAPSAVE.MOD and MAPEDIT.MOD (modules/mapload.c, mapimg.c, mapsave.c,
// mapedit.c) on a PC: tests/test_map_doc.py. usage: map_doc_host dir name step..., a step one of load, revert,
// rebuild, save, saveas NEWNAME; the editor's context: view C (the view's chunk), cursor X Y, anchor X Y, pick
// K C (an object of chunk C), tool T (MAP_TOOL_*), tile N, pal N, stamp N; MAPEDIT.MOD's requests: apply,
// undo, redo, delete, earlier, later; dump FILE (the image, 32 KiB).
// Each step runs the module MAPVIEW.MOD would ask for, on the same context and PSRAM, then the ones each asks
// for (MAP_RUN), as the browser's ViewMap would: load and revert read dir/name into the document, then its
// image is built (written to $MAPDOC_IMAGE if set), rebuild builds it again, save and saveas write it. Prints
// a line per step: "<step> status <module_status> state <state> box <the last box's text>", then the
// document's lines and strings counts. Fault injection for ModStream: MAPDOC_FAIL_WRITE=n (the nth write fails),
// MAPDOC_SHORT_WRITE=n (writes half), MAPDOC_FAIL_RENAME=n, MAPDOC_FAIL_OPEN=1.
#include <dirent.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define int short // the modules are built with 16-bit ints, like SDCC
#include "../modules/mapview.h"
#include "../modules/lib/mapdoc.h"
#include "../src/fatfs/file_api.h"
#undef int

static unsigned char psram[16 << 20];
// one window, as the device's $BE00: a pointer into it sees the next block selected (the modules must copy first)
static unsigned char window_buf[512];
static unsigned long window_at;
unsigned char* psram_window = window_buf;
static void psram_flush(void) { memcpy(psram + window_at, window_buf, 512); }
void psram_select(unsigned short block) {
  psram_flush();
  window_at = (unsigned long)block * 512;
  memcpy(window_buf, psram + window_at, 512);
}

static char base[1024]; // the map's folder (module_dir)
static char box[256];
static jmp_buf abort_to;
static unsigned char abort_result;

typedef struct { unsigned short block, blocks; unsigned long size; } ModuleLoad; // sdk.h's, 16-bit ints
typedef struct { unsigned char handle[64]; const char* data; unsigned short count, done; unsigned long position; } ModuleStream;

void ModBox(const char* text) { snprintf(box, sizeof(box), "%s", text); }
void ModMenu(const char* lines, unsigned char count, unsigned char selected) { // its rows joined by \n, as ModBox's
  unsigned char i;
  (void)selected;
  box[0] = 0;
  for (i = 0; i < count; ++i) snprintf(box + strlen(box), sizeof(box) - strlen(box), "%s%s", i ? "\n" : "", lines + i * 20);
}
void ModHideBox(void) {}
void ModText(unsigned char row, unsigned char col, const char* text) { (void)row; (void)col; snprintf(box, sizeof(box), "footer %s", text); }
// keys from a step's script (u d l r a b s: up, down, left, right, A, B, Start), then B; none: any key
static const char* keys;
unsigned char ModKey(void) {
  static const char names[] = "udlrabs";
  static const unsigned char codes[] = {0x82, 0x83, 0x80, 0x81, 10, 8, 0x89};
  const char* k;
  if (!keys) return 1;
  if (!*keys) return 8;
  k = strchr(names, *keys++);
  return k ? codes[k - names] : 1;
}
// FS_DIR_* over the map's folder (the only one the map modules list)
unsigned char ModDirectory(unsigned char mode, const char* path, void* entry) {
  static DIR* d;
  struct dirent* e;
  FileEntry* f = entry;
  (void)path;
  if (mode == FS_DIR_OPEN) return !(d = opendir(base));
  if (mode == FS_DIR_CLOSE) {
    closedir(d);
    return 0;
  }
  memset(f, 0, sizeof(*f));
  while ((e = readdir(d)) && e->d_name[0] == '.');
  if (e) {
    snprintf(f->name, sizeof(f->name), "%s", e->d_name);
    f->dir = e->d_type == DT_DIR;
  }
  return 0;
}
unsigned char ModBackground(unsigned char mode, unsigned short scroll) { (void)mode; (void)scroll; return 0; }
void ModAbort(unsigned char result) { abort_result = result; longjmp(abort_to, 1); }
unsigned long ModStat(unsigned char which) { (void)which; return 0; }
unsigned char ModSector(unsigned long sector, unsigned short block) { (void)sector; (void)block; return 1; }
// a string as "#id", a piece of one "#id.n": the tests read them back
char* ModString(char* dest, unsigned short id) {
  if (id >> 12) return dest + sprintf(dest, "#%u.%u", id & 0xFFF, id >> 12);
  return dest + sprintf(dest, "#%u", id);
}

// like the OS's ModLoad: from the map's folder, then each folder above it
unsigned char ModLoad(const char* name, ModuleLoad* load) {
  char dir[1024], full[2048];
  FILE* f;
  long size;
  snprintf(dir, sizeof(dir), "%s", base);
  while (1) {
    snprintf(full, sizeof(full), "%s/%s", dir, name);
    if ((f = fopen(full, "rb"))) break;
    char* slash = strrchr(dir, '/');
    if (!slash || slash == dir) return 1;
    *slash = 0;
  }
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

// the map's bytes (the host's open file)
unsigned char ModRead(unsigned long offset, char* dest, unsigned char length) {
  char full[2048];
  FILE* f;
  size_t n;
  extern char* host_map_name;
  snprintf(full, sizeof(full), "%s/%s", base, host_map_name);
  if (!(f = fopen(full, "rb"))) return 0;
  fseek(f, (long)offset, SEEK_SET);
  n = fread(dest, 1, length, f);
  fclose(f);
  return (unsigned char)n;
}
char* host_map_name;

// ModStream over the PC's files: the handle holds the FILE*
static unsigned char scratch[512];
static int writes, renames;
static int Env(const char* name) { const char* v = getenv(name); return v ? atoi(v) : 0; }
static const char* Local(const char* path) { // the stream's paths are dir/name: under base's parent
  static char full[2048];
  snprintf(full, sizeof(full), "%s%s", getenv("MAPDOC_ROOT") ? getenv("MAPDOC_ROOT") : "", path);
  return full;
}
unsigned char ModStream(unsigned char op, void* stream) {
  ModuleStream* s = stream;
  FILE* f;
  memcpy(&f, s->handle, sizeof(f));
  switch (op) {
    case 0: case 1: case 2:
      if (op == 2 && Env("MAPDOC_FAIL_OPEN")) return 1;
      if (!(f = fopen(Local(s->data), op == 0 ? "rb" : op == 1 ? "ab" : "wb"))) return 4; // FR_NO_FILE
      memcpy(s->handle, &f, sizeof(f));
      return 0;
    case 4: {
      unsigned short n = s->count;
      ++writes;
      if (Env("MAPDOC_FAIL_WRITE") == writes) return 1; // FR_DISK_ERR
      if (Env("MAPDOC_SHORT_WRITE") == writes) n /= 2; // the card's full
      s->done = (unsigned short)fwrite(s->data, 1, n, f);
      return 0;
    }
    case 6:
      fclose(f);
      return 0;
    case 7:
      *(unsigned char**)stream = scratch;
      return 0;
    case 9:
      return remove(Local(s->data)) ? 4 : 0;
    case 10: {
      const char* to;
      char from[2048];
      struct stat st;
      memcpy(&to, s->handle, sizeof(to));
      ++renames;
      if (Env("MAPDOC_FAIL_RENAME") == renames) return 1;
      snprintf(from, sizeof(from), "%s", Local(s->data));
      if (stat(from, &st)) return 4; // FR_NO_FILE
      if (!stat(Local(to), &st)) return 8; // FR_EXIST
      snprintf(from, sizeof(from), "%s", Local(s->data));
      return rename(from, Local(to)) ? 1 : 0;
    }
  }
  return 19;
}

unsigned char MapLoadMain(MapContext* c);
unsigned char MapImgMain(MapContext* c);
unsigned char MapSaveMain(MapContext* c);
unsigned char MapEditMain(MapContext* c);
unsigned char MapChunkMain(MapContext* c);
unsigned char MapDoorMain(MapContext* c);

int main(int argc, char** argv) {
  static MapContext c;
  static char name[256], newname[256];
  int i;
  if (argc < 4) {
    fprintf(stderr, "usage: map_doc_host dir name step...\n");
    return 2;
  }
  snprintf(base, sizeof(base), "%s%s", getenv("MAPDOC_ROOT") ? getenv("MAPDOC_ROOT") : "", argv[1]);
  snprintf(name, sizeof(name), "%s", argv[2]);
  c.dir = argv[1];
  c.name = name;
  host_map_name = name;
  c.state = MAP_NEW;
  for (i = 3; i < argc; ++i) {
    unsigned char status;
    const char* step = argv[i];
    box[0] = 0;
    if (!strcmp(step, "saveas")) {
      snprintf(newname, sizeof(newname), "%s", argv[++i]);
      snprintf(MAP_SAVE_NAME(&c), 65, "%s", newname);
      c.state = MAP_SAVE_AS;
    }
    else if (!strcmp(step, "save")) c.state = MAP_SAVE;
    else if (!strcmp(step, "rebuild")) c.state = MAP_REBUILD;
    else if (!strcmp(step, "revert")) c.state = MAP_REVERT;
    else if (!strcmp(step, "load")) c.state = MAP_NEW;
    else { // the editor's
      static const char* asks[] = {"", "", "apply", "undo", "redo", "delete", "", "earlier", "later", "collide"};
      unsigned char a;
      if (!strcmp(step, "view")) { c.view[0] = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "cursor") || !strcmp(step, "anchor") || !strcmp(step, "pick")) {
        unsigned char* to = step[0] == 'c' ? c.cursor : step[0] == 'a' ? c.anchor : &c.pick;
        to[0] = (unsigned char)atoi(argv[++i]);
        if (step[0] == 'p') c.pick_chunk = (unsigned char)atoi(argv[++i]);
        else to[1] = (unsigned char)atoi(argv[++i]);
        continue;
      }
      if (!strcmp(step, "tool")) { c.tool = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "tile")) { c.tile = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "pal")) { c.pal = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "stamp")) { c.stamp = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "chunk") || !strcmp(step, "door")) { // MAPCHUNK.MOD's box at the cursor's chunk, MAPDOOR.MOD's
        keys = argv[++i];
        c.run = step[0] == 'c' ? MAP_CHUNK : MAP_DOOR;
      }
      else if (!strcmp(step, "coll")) { c.coll = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "extra")) { c.extra = (unsigned char)atoi(argv[++i]); continue; }
      if (!strcmp(step, "dump")) {
        FILE* f = fopen(argv[++i], "wb");
        fwrite(psram + (unsigned long)MAP_IMG * 512, 1, MAP_IMG_BLOCKS * 512, f);
        fclose(f);
        continue;
      }
      if (c.run != MAP_CHUNK && c.run != MAP_DOOR) {
        for (a = 0; a < sizeof(asks) / sizeof(*asks) && strcmp(step, asks[a]); ++a);
        if (a == sizeof(asks) / sizeof(*asks) || !*asks[a]) { fprintf(stderr, "unknown step %s\n", step); return 2; }
        c.request = a;
        c.run = MAP_EDIT;
      }
    }
    if (c.run != MAP_EDIT && c.run != MAP_CHUNK && c.run != MAP_DOOR)
      c.run = c.state == MAP_REBUILD ? MAP_IMAGE : c.state >= MAP_SAVE && c.state <= MAP_SAVE_AS ? MAP_SAVER : MAP_LOAD;
    do {
      unsigned char run = c.run;
      if (setjmp(abort_to)) status = abort_result;
      else status = run == MAP_IMAGE ? MapImgMain(&c) : run == MAP_SAVER ? MapSaveMain(&c) : run == MAP_EDIT ? MapEditMain(&c) :
               run == MAP_CHUNK ? MapChunkMain(&c) : run == MAP_DOOR ? MapDoorMain(&c) : MapLoadMain(&c);
    } while (status == MAP_RUN && c.run);
    c.run = 0;
    psram_flush(); // (the harness reads PSRAM itself below)
    printf("%s status %u state %u box %s\n", step, status, c.state, box);
    if (getenv("MAPDOC_PAUSE")) { // (the test changes the files between steps)
      fflush(stdout);
      getchar();
    }
    if (getenv("MAPDOC_CONTEXT")) printf("  pick %u chunk %u tool %u tile %u pal %u stamp %u dirty %u kept %u box %u,%u-%u,%u\n", c.pick, c.pick_chunk, c.tool,
           c.tile, c.pal, c.stamp, c.dirty, c.kept, c.box[0], c.box[1], c.box[2], c.box[3]);
    if (status == MAP_RUN && c.state == MAP_PARSED && getenv("MAPDOC_IMAGE")) {
      FILE* f = fopen(getenv("MAPDOC_IMAGE"), "wb");
      fwrite(psram + (unsigned long)MAP_IMG * 512, 1, MAP_IMG_BLOCKS * 512, f);
      fclose(f);
    }
  }
  {
    MapDoc* d = (MapDoc*)(psram + (unsigned long)MAP_DOC * 512);
    unsigned short n, ro = 0;
    for (n = 0; n < d->lines; ++n) {
      unsigned char* l = psram + (unsigned long)MAP_LINES * 512 + (unsigned long)n * MAP_LINE_SIZE;
      if (l[LINE_KIND] == K_UNKNOWN) printf("unknown line %u\n", n + 1);
      if (l[LINE_KIND] == K_CHUNK && (l[LINE_FLAGS] & LINE_READ_ONLY)) ++ro;
    }
    printf("lines %u strings %u stamps %u chunks %u read-only chunks %u map read-only %u crlf %u eol %u undos %u redos %u\n",
           d->lines, d->strings, d->stamps, d->chunks, ro, d->read_only, d->crlf, d->eol, d->undos, d->redos);
  }
  return 0;
}
