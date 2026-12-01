#ifndef FATPAK_BROWSER_INFO_H
#define FATPAK_BROWSER_INFO_H
#include "browse.h"
unsigned char ShowFileInfo(char* path, const FileEntry* entry, BrowseContext* c); // FILEINFO.MOD: 0, or ACTION_OPEN + a mode (A: VIEW_AUTO)
#endif
