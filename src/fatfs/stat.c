// Exact-path metadata between module invocations. Uses FatFs's shared info,
// never the editor's file handle or the browser's sorted/filtered list.
#include "fatfs.h"
#include <string.h>

extern FILINFO info;
unsigned char FileStat(const char* path, FileEntry* entry) {
  unsigned char result = FileMount();
  if (result) return result;
  if (!*path || (path[0] == '/' && !path[1])) {
    entry->dir = 1;
    memset(&entry->size, 0, 8);
    return 0;
  }
  result = f_stat(path, &info);
  if (!result) {
    entry->dir = !!(info.fattrib & AM_DIR);
    // SDCC: contiguous DWORD size, WORD date, WORD time in both records.
    memcpy(&entry->size, &info.fsize, 8);
  }
  return result;
}
