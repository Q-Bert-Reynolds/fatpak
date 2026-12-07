// Exact-path metadata between module invocations. Uses FatFs's shared info,
// never the editor's file handle or the browser's sorted/filtered list.
#include "fatfs.h"
#include <string.h>

extern FILINFO info;
unsigned char FileStat(const char* path, FileEntry* entry) {
  unsigned char result; // f_stat mounts the volume; the synthetic root needs no lookup.
  if (!*path) {
    // Populate the same contiguous size/date/time fields used for real entries.
    memset(&info, 0, 9);
    info.fattrib = AM_DIR;
  }
  else if ((result = f_stat(path, &info))) return result;
  {
    entry->dir = ((unsigned char)(info.fattrib & AM_DIR)) >> 4;
    // SDCC: contiguous DWORD size, WORD date, WORD time in both records.
    memcpy(&entry->size, &info.fsize, 8);
  }
  return 0;
}
