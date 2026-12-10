// What GIT.MOD's pages share (notes/GIT.md): git.c's commands and console on page 1, git_core.c
// on page 2, git_object.c and the inflater on page 3. All of it is BSS in WRAMX, which every page
// sees; code and literals are only seen by their own page.
#ifndef FATPAK_GIT_MODULE_H
#define FATPAK_GIT_MODULE_H
#include "../../build/modules/sdk.h"
#include "../lib/stream.h"
#include "git_core.h"

extern ModuleStream git_in, git_out; // reading: a file, an object; writing
extern unsigned char git_io_error; // a read or write failed since it was cleared
extern char git_text[130]; // a line to print, a config line
extern unsigned char git_id[GIT_ID_SIZE];
extern char git_hex[GIT_HEX_SIZE + 1];
void GitPrint(const char* text); // page 1: a console line

// Making an object (git_write.c, page 2): Start, Data any number of times (size bytes in all),
// End. temp: where to write it (stored zlib), 0 to only hash it. Start returns 1 if temp won't
// open; End sets git_id and git_hex, returns git_io_error (the size not met counts).
// Its buffers are in the inflater's tables (git_inflate.h), free while nothing inflates.
typedef struct {
  GitSha1 sha;
  GitU32 adler, remaining;
  unsigned int block_left;
  unsigned char header[GIT_HEADER_MAX], zlib[GIT_ZLIB_END];
} GitWriteBuffers;
unsigned char GitWriteStart(unsigned char type, GitU32 size, const char* temp);
void GitWriteData(const unsigned char* data, unsigned int n);
unsigned char GitWriteEnd(void);

// A loose object: open path, inflate it, take its header. mode: what cat-file wants.
#define GIT_OBJECT_TYPE 0 // the header only
#define GIT_OBJECT_SIZE 1
#define GIT_OBJECT_EXISTS 2
#define GIT_OBJECT_PRINT 3 // and its contents to GitPrint: text by lines, trees as Git lists them
#define GIT_OBJECT_MISSING 1 // results: no such file
#define GIT_OBJECT_BAD 2 // not zlib, not "<type> <size>\0", a size that differs, the checksum
extern unsigned char git_object_type; // GIT_BLOB, GIT_TREE, GIT_COMMIT, GIT_TAG
extern GitU32 git_object_size;
unsigned char GitObjectRead(const char* path, unsigned char mode);

#endif
