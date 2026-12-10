// Command dispatch after TERMINAL has returned and its page is restored.
#include "browse.h"
#include "terminal.h"
#include "info.h"
#include "viewer.h"
#include "../modules/runtime.h"
#include "../ui/text.h"
#include "../editor/state.h"
#include "../editor/build.h"
#include "../fatfs/fatfs.h"
#include "../fatfs/file_api.h"

extern unsigned char tile_buffer[];
extern unsigned char fs_AppendText(const char* path, const char* text, unsigned int n);
extern unsigned char FileStat(const char* path, FileEntry* entry);
// Inline assembly keeps these host adapters within the existing OS pages.
// Layout assertions guard the offsets used below (the context is host-private).
#include <stddef.h>
typedef char BrowserEntryOffset[offsetof(BrowseContext, entry) == 258 ? 1 : -1];
typedef char BrowserLengthOffset[offsetof(BrowseContext, length) == 270 ? 1 : -1];
typedef char BrowserViewOffset[offsetof(BrowseContext, view) == 272 ? 1 : -1];
typedef char BrowserSortedOffset[offsetof(BrowseContext, sorted) == 281 ? 1 : -1];
typedef char BrowserResultOffset[offsetof(BrowseContext, result) == 274 ? 1 : -1];
typedef char BrowserTerminalOffset[offsetof(BrowseContext, terminal) == 282 ? 1 : -1];
typedef char RequestCommandOffset[offsetof(TerminalCommandContext, command) == 6 ? 1 : -1];
typedef char RequestDestinationOffset[offsetof(TerminalCommandContext, destination) == 10 ? 1 : -1];
typedef char OutputCountOffset[offsetof(TerminalCommandContext, output) + offsetof(ModuleCommandOutput, count) == 50 ? 1 : -1];
typedef char RequestSize[sizeof(TerminalCommandContext) == 54 ? 1 : -1];

// Run only with page 13 restored. RunModule clears module_context each time.
static unsigned char Dispatch(TerminalCommandContext* request) __naked {
  (void)request;
  __asm
    push de
.loop:
    pop de
    push de
    ld hl, _module_context
    ld [hl], e
    inc hl
    ld [hl], d
    ld de, S_TERMINAL_SHELL_PATH
    call _Str
    ld d, b
    ld e, c
    ld a, MODULE_TERMCMD
    call _RunModule
    or a, a
    jr z, .status
    call _ShowModuleError
    xor a, a
    jr .return
.status:
    ld a, [_module_status]
    cp a, TERMINAL_MKDIR
    jr c, .return
    cp a, TERMINAL_OPEN
    jr nc, .return
    pop de
    push de
    ld hl, 6
    add hl, de
    ld [hl], a
    push af
    ld hl, 10
    add hl, de
    ld c, [hl]
    inc hl
    ld b, [hl]
    ld a, [de]
    ld l, a
    inc de
    ld a, [de]
    ld d, a
    ld e, l
    pop af
    cp a, TERMINAL_COPY
    jr nz, .move
    call _FileCopy
    jr .done
.move:
    cp a, TERMINAL_MOVE
    jr nz, .touch
    call _FileRename
    jr .done
.touch:
    cp a, TERMINAL_TOUCH
    jr nz, .mkdir
    // A zero-byte append updates the timestamp without changing file contents.
    ld bc, 0
    push bc
    call _fs_AppendText
    jr .done
.mkdir:
    cp a, TERMINAL_MKDIR
    jr nz, .unlink
    call _f_mkdir
    jr .done
.unlink:
    call _f_unlink
.done:
    pop de
    push de
    ld hl, 7
    add hl, de
    ld [hl], a
    jr .loop
.return:
    pop de
    ret
  __endasm;
}

// Only runs with host pages restored. A module stages the destination in the
// owned output arena; copy it to host WRAM before invoking filesystem helpers.
extern unsigned char buffer[];
extern void SetWindowBlock(unsigned int block);
static void RedirectFile(TerminalCommandContext* request) {
  unsigned char i;
  BrowseContext* browser = request->browser;
  if (request->invocation.continuation[0] == 3) {
    request->error = FileDelete(browser->path);
    return;
  }
  SetWindowBlock(SORT_META);
  for (i = 0; i < PATH_SIZE; ++i) {
    buffer[256 + i] = ((volatile unsigned char*)0xBF00)[i];
    if (!buffer[256 + i]) break;
  }
  request->error = i == PATH_SIZE ? 6 : FileRename(browser->path, (char*)buffer + 256);
}

// One approved assembler or compiler phase at a time; the adapter owns the live
// context in browser WRAM0. Restore the host before polling input or invoking another module.
static void TerminalService(TerminalCommandContext* request) __naked {
  (void)request;
  __asm
    ld hl, 38              ;// command.continuation[0]
    add hl, de
    ld a, [hl+]
    cp a, 4
    jr nc, .assemble
    call _RedirectFile
    ret
.assemble:
    push de
    ld a, 19
    jr nz, .result         ;// operation 4 only
    ld hl, 14
    add hl, de
    ld a, [hl+]
    cp a, COMMAND_VERSION
    ld a, 19
    jr nz, .result
    ld a, [hl+]
    cp a, COMMAND_SIZE
    ld a, 19
    jr nz, .result
    ld a, [hl+]
    sub a, COMMAND_ASM     ;// COMMAND_ASM or COMMAND_CC
    cp a, 2
    ld a, 19
    jr nc, .result
    ld a, [hl]
    cp a, COMMAND_SERVICE
    ld a, 19
    jr nz, .result
    ld hl, 39
    add hl, de
    ld a, [_doc_large]
    or a, a
    ld a, $FE
    jr nz, .result
    ld a, [hl]             ;// only BUILD_ASM (1), BUILD_LINK (0) and a CC pass (3)
    ld b, a
    cp a, 2
    jr c, .phase
    cp a, 3
    ld a, 19
    jr nz, .result
.phase:
    ld a, [de]
    ld l, a
    inc de
    ld a, [de]
    ld d, a
    ld e, l
    ld a, e
    ld [_module_dir], a
    ld a, d
    ld [_module_dir+1], a
    ld a, 2                ;// strict include roots and cooperative cancellation
    ld [_build_c], a
    ld hl, 275
    add hl, de
    ld a, [hl+]
    ld d, [hl]
    ld e, a
    ld a, b
    cp a, 3
    jr z, .compile
    call _BuildModule
.ran:
    push af
    call _HideBox
    pop af
.result:
    pop de
    ld hl, 7
    add hl, de
    ld [hl], a
    ld hl, 39
    add hl, de
    ld a, [_module_status]
    ld [hl], a
    xor a, a
    ld [_module_dir], a
    ld [_module_dir+1], a
    ld [_build_c], a
    ret
.compile:                  ;// the pass the CcContext names (next, path): CCA, CCB or CCC
    ld a, [de]
    sub a, MODULE_CCA
    cp a, 3
    ld a, 19
    jr nc, .ran
    ld hl, _module_context
    ld a, e
    ld [hl+], a
    ld [hl], d
    ld hl, _module_progress
    ld [hl], LOW(_BuildProgress)
    inc hl
    ld [hl], HIGH(_BuildProgress)
    ld a, [de]
    inc de
    inc de
    call _RunModule
    or a, a
    jr nz, .ran            ;// it didn't load: the FRESULT
    call _BuildPoll        ;// pages and handles restored: cancel?
    or a, a
    jr z, .ran
    ld a, 32               ;// BUILD_STOP
    jr .ran
  __endasm;
}

static unsigned char Tools(TerminalCommandContext* request) __naked {
  (void)request;
  __asm
    push de
.run:
    ld hl, _module_context
    ld [hl], e
    inc hl
    ld [hl], d
    ld de, S_TERMINAL_TOOL_PATH
    call _Str
    ld d, b
    ld e, c
    ld a, MODULE_TERMTOOL
    call _RunModule
    or a, a
    jr z, .status
    call _ShowModuleError
    xor a, a
    jp .return
.status:
    ld a, [_module_status]
    cp a, TERMINAL_COMMAND_FILE
    jr nz, .build
    pop de
    push de
    call _TerminalService
    pop de
    push de
    jr .run
.build:
    cp a, TERMINAL_BUILD
    jr nz, .info
    pop de
    push de
    call _TerminalBuild
    pop de
    push de
    ld hl, 50             ;// output.count: skip empty diagnostic chunks
    add hl, de
    ld a, [hl+]
    or a, [hl]
    ld hl, 6
    add hl, de
    ld [hl], TERMINAL_BUILD_RESULT
    jr z, .run
    ld [hl], TERMINAL_COMMAND_OUTPUT
    jr .run
.info:
    pop de
    push de
    ld hl, 6
    add hl, de
    ld a, [hl]
    cp a, TERMINAL_COMMAND_OUTPUT
    jr nz, .infoStatus
    ld [hl], TERMINAL_BUILD_RESULT
    jr .run
.infoStatus:
    ld a, [_module_status]
    cp a, BROWSE_INFO
    jr nz, .return
    pop hl
    push hl
    ld e, [hl]
    inc hl
    ld d, [hl]
    push de
    ld hl, 258
    add hl, de
    ld c, [hl]
    inc hl
    ld b, [hl]
    push de
    call _ShowFileInfo
    pop de
    cp a, ACTION_OPEN
    jr nc, .open
    xor a, a
    jr .return
.open:
    push af
    ld hl, 282
    add hl, de
    ld a, [hl]
    and a, 255 - TERMINAL_RETURN - TERMINAL_RESUME
    ld [hl], a
    dec hl
    ld [hl], 0
    ld hl, 258
    add hl, de
    ld c, [hl]
    inc hl
    ld b, [hl]
    ld a, [bc]
    cp a, '/'
    ld a, BROWSE_ACT
    jr nz, .start
    ld a, BROWSE_LIST
.start:
    ld hl, 271
    add hl, de
    ld [hl+], a
    pop af
    sub a, ACTION_OPEN
    ld [hl], a
    dec hl
    dec hl
    ld a, [hl]
    ld l, a
    ld h, 0
    add hl, de
    ld [hl], 0
    ld a, BROWSE_TERMINAL
.return:
    pop de
    ret
  __endasm;
}

// A build's extended request borrows the browser's idle find buffer. Its
// selection name is restored before returning; ordinary commands keep the
// original 14-byte request and do not pay for a 32-byte command record.
typedef char BrowserFindOffset[offsetof(BrowseContext, find) == 193 ? 1 : -1];
typedef char BrowserFindSize[sizeof(((BrowseContext*)0)->find) == 65 ? 1 : -1];
typedef char FindFitsRequest[sizeof(TerminalCommandContext) <= FS_NAME_SIZE ? 1 : -1];
typedef char CommandScratchBlock[SORT_META == 0x3A7F ? 1 : -1];
static unsigned char BuildRequest(TerminalCommandContext* base) __naked {
  (void)base;
  __asm
    ld a, [de]
    ld c, a
    inc de
    ld a, [de]
    ld b, a
    dec de
    ld hl, 193
    add hl, bc
    push de                 ;// original request
    push hl                 ;// browser find buffer
    ld de, $3A7F            ;// SORT_META, guarded above
    call _SetWindowBlock
    pop hl
    push hl
    ld de, $BE80            ;// byte 128: leave sort/filter metadata intact
    ld bc, 65
    call mem_Copy
    pop de
    pop hl
    push de                 ;// find buffer, for restoration
    ld bc, 14
    call mem_Copy           ;// base request -> borrowed find buffer
    pop de
    push de
    call _Tools
    push af
    ld de, $3A7F
    call _SetWindowBlock
    ld hl, sp+2
    ld e, [hl]
    inc hl
    ld d, [hl]
    ld hl, $BE80
    ld bc, 65
    call mem_Copy
    pop af
    pop de
    ret
  __endasm;
}

// DE = browser, A = command. A host-owned 14-byte base request and one open-handle
// flag stay on the stack; the 128-byte destination uses the console text cache.
unsigned char TerminalCommand(void* browser, unsigned char command) __naked {
  (void)browser; (void)command;
  __asm
    add sp, -16
    ld hl, sp+0
    ld [hl], e
    inc hl
    ld [hl], d
    ld hl, sp+6
    ld [hl+], a
    ld [hl], 0
    ld hl, sp+14
    ld [hl], 0
    cp a, TERMINAL_EXECUTE
    jr nz, .command
    ld hl, 282
    add hl, de
    ld a, [hl]
    or a, TERMINAL_WRITES | TERMINAL_COPY_HOST | TERMINAL_FILES_HOST | TERMINAL_TOOLS_HOST | TERMINAL_COMMANDS_HOST
    ld [hl], a
    ld hl, sp+8
    ld a, LOW(_file_dir)
    ld [hl+], a
    ld a, HIGH(_file_dir)
    ld [hl+], a
    ld a, LOW(tile_buffer)
    ld [hl+], a
    ld a, HIGH(tile_buffer)
    ld [hl+], a
    ld a, LOW(_file_name)
    ld [hl+], a
    ld [hl], HIGH(_file_name)
    ld hl, sp+0
    ld d, h
    ld e, l
    call _Tools
    call _Dispatch
    or a, a
    jp z, .return
    ld hl, sp+6
    ld [hl], a
.command:
    cp a, TERMINAL_HISTORY
    jr c, .reader
    cp a, TERMINAL_EXECUTE
    jr c, .tools
    cp a, TERMINAL_OPEN
    jr c, .reader
    cp a, TERMINAL_GIT
    jr z, .reader
.tools:
    ld hl, sp+0
    ld d, h
    ld e, l
    cp a, TERMINAL_BUILD
    jr nz, .legacyTools
    call _BuildRequest
    jp .return
.legacyTools:
    call _Tools
    jp .return
.reader:
    cp a, TERMINAL_STAT
    jr nz, .file
    ld hl, sp+0
    ld e, [hl]
    inc hl
    ld d, [hl]
    ld hl, 258
    add hl, de
    ld c, [hl]
    inc hl
    ld b, [hl]
    call _FileStat
    ld hl, sp+7
    ld [hl], a
    jr .run
.file:
    sub a, TERMINAL_CAT
    cp a, TERMINAL_HEX - TERMINAL_CAT + 1
    jr nc, .run
    ld hl, sp+0
    ld e, [hl]
    inc hl
    ld d, [hl]
    call _FileViewOpen
    ld hl, sp+7
    ld [hl], a
    or a, a
    jr nz, .run
    ld hl, sp+14
    inc [hl]
    ld hl, sp+2
    ld d, h
    ld e, l
    ld hl, _view_size
    ld b, 4
.size:
    ld a, [hl+]
    ld [de], a
    inc de
    dec b
    jr nz, .size
.run:
    ld hl, sp+0
    ld c, [hl]
    inc hl
    ld b, [hl]
    ld hl, 274
    add hl, bc
    ld [hl], 0
    ld hl, sp+0
    ld a, l
    ld [_module_context], a
    ld a, h
    ld [_module_context + 1], a
    ld hl, sp+6
    ld a, [hl]
    ld de, S_TERMINAL_EDIT_PATH
    ld b, MODULE_TERMEDIT
    cp a, TERMINAL_COMPLETE
    jr z, .path
    ld de, S_TERMINAL_GIT_PATH
    ld b, MODULE_GIT
    cp a, TERMINAL_GIT
    jr z, .path
    ld de, S_TERMINAL_READ_PATH
    ld b, MODULE_TERMREAD
.path:
    push bc
    call _Str
    ld d, b
    ld e, c
    pop af                  ;// A: the module (B)
    call _RunModule
    push af
    ld hl, sp+16
    ld a, [hl]
    or a, a
    call nz, _FileViewClose
    ld hl, sp+8
    ld a, [hl]
    cp a, TERMINAL_LIST
    jr nz, .closed
    ld de, 0
    push de
    ld a, FS_DIR_CLOSE
    call _FileDirectory
.closed:
    pop af
    or a, a
    call nz, _ShowModuleError
    xor a, a
.return:
    add sp, 16
    ret
  __endasm;
}
