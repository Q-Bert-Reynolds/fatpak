#ifndef FATPAK_MODULE_STREAM_H
#define FATPAK_MODULE_STREAM_H
#include "../../build/modules/sdk.h"
// ABI 22. A handle belongs to one invocation, must be closed before returning,
// and may coexist with ModRead/the editor's handles. All buffers live in WRAM.
// READ/WRITE set done; callers must check short writes and CLOSE errors.
#define STREAM_READ_OPEN 0
#define STREAM_APPEND_OPEN 1
#define STREAM_REPLACE_OPEN 2
#define STREAM_READ 3
#define STREAM_WRITE 4
#define STREAM_SEEK 5
#define STREAM_CLOSE 6
#define STREAM_SCRATCH 7 // writes the address of 512 shared host-WRAM bytes to a WRAM pointer
// No open handle: data is a path in WRAM, FatFs's result. GIT.MOD's objects and refs.
#define STREAM_MKDIR 8
#define STREAM_UNLINK 9 // a file or an empty folder
#define STREAM_RENAME 10 // data to the name whose address is in handle (StreamRenameTo); refused if that exists
#define StreamRenameTo(s, name) (*(const char**)(s)->handle = (name))
// An open file's size: FatFs's FIL keeps it at offset 10 (obj.objsize; src/modules/stream.c checks).
#define STREAM_SIZE_AT 10
#ifdef HOST_TEST // little-endian bytes, at any alignment
#define StreamSize(s) ((unsigned long)(s)->handle[10] | (unsigned long)(s)->handle[11] << 8 | \
  (unsigned long)(s)->handle[12] << 16 | (unsigned long)(s)->handle[13] << 24)
#else
#define StreamSize(s) (*(unsigned long*)((s)->handle + STREAM_SIZE_AT))
#endif
typedef struct {
  unsigned char handle[64];
  const char* data;
  unsigned int count, done;
  unsigned long position;
} ModuleStream;
#endif
