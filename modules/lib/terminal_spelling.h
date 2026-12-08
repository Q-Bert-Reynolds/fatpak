#ifndef FATPAK_TERMINAL_SPELLING_H
#define FATPAK_TERMINAL_SPELLING_H
static unsigned char PathFold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
// Require actual directory-entry spelling (ASCII case aside). FAT also accepts
// short-name aliases and strips trailing dots/spaces; those must not bypass
// the occupied-directory checks below. Scan raw names, including hidden entries.
// Return 1 for an existing entry, 2 for a permitted new leaf, or 0 on failure.
static unsigned char Spelled(const char* name, unsigned char create) {
  unsigned char i = 0, end, j, found = 1, error;
  c->path[0] = 0;
  while (name[i]) {
    end = i + 1;
    while (name[end] && name[end] != '/') ++end;
    if (name[end - 1] == '.' || name[end - 1] == ' ') return 0;
    if (ModDirectory(FS_DIR_OPEN, c->path, 0)) return 0;
    found = 0;
    for (;;) {
      error = ModDirectory(FS_DIR_NEXT, 0, c->entry);
      if (error || !c->entry->name[0]) break;
      j = 0;
      while (i + 1 + j < end && c->entry->name[j] &&
        (PathFold(name[i + 1 + j]) == PathFold(c->entry->name[j]))) ++j;
      if (i + 1 + j == end && !c->entry->name[j]) { found = 1; break; }
    }
    if (found && !create && !c->entry->dir) {
      spelling_error = 1;
      found = 0;
    }
    if (ModDirectory(FS_DIR_CLOSE, 0, 0)) return 0;
    if (error || (!found && !(create == 1 && !name[end]))) return 0;
    while (i < end) { c->path[i] = name[i]; ++i; }
    c->path[i] = 0;
  }
  return found ? 1 : 2;
}
#endif
