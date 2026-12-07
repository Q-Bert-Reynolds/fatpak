// Path assembly and display (the names' code page: charset.c).
#include "paths.h"
#include "../ui/text.h"
#include "../editor/state.h"
#include "../editor/settings.h"

// path with a 0, "/" for the root, its end with ... if it's longer than count chars
void PutPath(char* dest, const char* path, unsigned char count) {
  unsigned char length = 0;
  while (path[length]) ++length;
  if (!length) path = "/";
  else if (length > count) {
    dest = PutText(dest, "...");
    path += length - count;
  }
  *ToLatin1(dest, path, count) = 0;
}

// dir + "/" + name with a 0, returns 0 if it doesn't fit in size bytes
// DE: destination, BC: directory; name and byte capacity are stack arguments.
unsigned char JoinPath(char* dest, const char* dir, const char* name, unsigned char size) __naked {
  (void)dest; (void)dir; (void)name; (void)size;
  __asm
    ld hl, sp+4
    ld h, [hl]
    ld l, 0
.copy:
    ld a, [bc]
    or a, a
    jr z, .end
    dec h
    jr z, .failed
    ld [de], a
    inc de
    inc bc
    jr .copy
.end:
    ld a, l
    or a, a
    jr nz, .done
    dec h
    jr z, .failed
    ld a, '/'
    ld [de], a
    inc de
    ld a, h
    ld hl, sp+2
    ld c, [hl]
    inc hl
    ld b, [hl]
    ld h, a
    ld l, 1
    jr .copy
.done:
    xor a, a
    ld [de], a
    inc a
    jr .return
.failed:
    xor a, a
.return:
    pop hl
    add sp, 3
    jp hl
  __endasm;
}

// Keep Save pointed at the same document after moving it or an ancestor.
void FileMoved(const char* source, const char* destination) {
  char old[PATH_SIZE + FS_NAME_SIZE], target[PATH_SIZE + FS_NAME_SIZE];
  unsigned char prefix = 0, size = 0, length = 0, slash = 0;
  JoinPath(old, file_dir, file_name, sizeof(old));
  while (source[prefix] && source[prefix] == old[prefix]) ++prefix;
  if (source[prefix] || (old[prefix] && old[prefix] != '/')) return;
  while (destination[size]) ++size;
  while (old[prefix + length]) ++length;
  if ((unsigned int)size + length >= sizeof(target)) goto unnamed;
  CopyName(PutText(target, destination), old + prefix);
  for (length = 0; target[length]; ++length) if (target[length] == '/') slash = length;
  if (slash >= PATH_SIZE) goto unnamed;
  CopyName(file_name, target + slash + 1);
  target[slash] = 0;
  CopyName(file_dir, target);
  SettingsSave();
  return;
unnamed:
  file_name[0] = 0; // Save As remains available if the new directory is too long
  file_dir[0] = 0;
  SettingsSave();
}
