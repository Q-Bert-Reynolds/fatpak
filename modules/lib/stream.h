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
typedef struct {
  unsigned char handle[64];
  const char* data;
  unsigned int count, done;
  unsigned long position;
} ModuleStream;
#endif
