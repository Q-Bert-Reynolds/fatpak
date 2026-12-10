// ABI 22: the caller owns its stream handle in WRAM. No editor/viewer FIL is
// borrowed, and no buffer or module pointer survives the module invocation.
#include "../fatfs/lib/ff.h"
typedef char StreamHandleFits[sizeof(FIL) <= 64 ? 1 : -1];
#include <stddef.h>
typedef char StreamSizeAt[offsetof(FIL, obj.objsize) == 10 ? 1 : -1]; // StreamSize (modules/lib/stream.h)

extern unsigned char buffer[512];
static void StreamSeek(void* stream);

// A: 0 read-open, 1 append-open, 2 replace-open, 3 read, 4 write,
// 5 seek, 6 close, 8 mkdir, 9 unlink, 10 rename (data to the name at the handle's start).
// DE: opaque FIL[64], data*, count, done, position.
unsigned char ModuleAPIStream(unsigned char op, void* stream) __naked {
  (void)op; (void)stream;
  __asm
    cp a, 7
    jr nz, .operation
    ld a, LOW(_buffer)
    ld [de], a
    inc de
    ld a, HIGH(_buffer)
    ld [de], a
    xor a, a
    ret
.operation:
    cp a, 3
    jr nc, .io
    ld c, a
    ld a, 1
    bit 0, c
    jr z, .replace
    ld a, 50
.replace:
    bit 1, c
    jr z, .open
    ld a, 10
.open:
    ld hl, 64
    add hl, de
    ld c, [hl]
    inc hl
    ld b, [hl]
    push af
    inc sp
    call _f_open
    ret
.io:
    cp a, 8
    jr c, .handle
    ld h, d
    ld l, e
    ld c, [hl]
    inc hl
    ld b, [hl]              ;// BC: the handle's first word, rename's new name
    ld hl, 64
    add hl, de
    ld e, [hl]
    inc hl
    ld d, [hl]              ;// DE: data, the path
    cp a, 9
    jp C, _f_mkdir
    jp Z, _f_unlink
    jp _f_rename
.handle:
    cp a, 6
    jp Z, _f_close
    cp a, 5
    jp Z, _StreamSeek
    cp a, 4
    jr z, .transfer
    cp a, 3
    jr z, .transfer
    ld a, 19
    ret
.transfer:
    ld hl, 68
    add hl, de
    push hl
    dec hl
    ld b, [hl]
    dec hl
    ld c, [hl]
    push bc
    dec hl
    ld b, [hl]
    dec hl
    ld c, [hl]
    cp a, 4
    jr nz, .read
    call _f_write
    ret
.read:
    call _f_read
    ret
  __endasm;
}

static void StreamSeek(void* stream) __naked {
  (void)stream;
  __asm
    ld hl, 73
    add hl, de
    ld b, [hl]
    dec hl
    ld c, [hl]
    push bc
    dec hl
    ld b, [hl]
    dec hl
    ld c, [hl]
    push bc
    call _f_lseek
    ret
  __endasm;
}
