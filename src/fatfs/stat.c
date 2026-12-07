// Exact-path metadata between module invocations. Uses FatFs's shared info,
// never the editor's file handle or the browser's sorted/filtered list.
#include "fatfs.h"

extern FILINFO info;
unsigned char FileStat(const char* path, FileEntry* entry) {
  unsigned char result = FileMount();
  if (result) return result;
  if (!*path || (path[0] == '/' && !path[1])) {
    entry->dir = 1;
    entry->size = entry->date = entry->time = 0;
    return 0;
  }
  result = f_stat(path, &info);
  if (!result) {
    entry->dir = !!(info.fattrib & AM_DIR);
    entry->size = info.fsize;
    entry->date = info.fdate;
    entry->time = info.ftime;
  }
  return result;
}
