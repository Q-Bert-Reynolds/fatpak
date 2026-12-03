// EDIT > FIND and REPLACE, F3: FIND.MOD (modules/find.c) asks for the text and searches the text buffer; these
// are the host's side, in asm for size (the pages are nearly full; find.banks spreads them): the launcher and
// ABI 16's entries (modules/abi.json "far": their thunks resident). ModType is editor.c's.
#include "find.h"
#include "state.h"
#include "../modules/runtime.h"

// A = FIND_SEARCH, FIND_REPLACE, FIND_AGAIN or FIND_NEXT. The module's context: the mode, the cursor, the selection's
// other end (the cursor without one). The path is a string (S_FIND_PATH): Str's buffer is resident, as RunModule's
// loader needs (it runs with other pages), and the pages had no room for it
void Find(unsigned char mode) __naked {
  (void)mode;
  __asm
    ld c, a
    cp a, FIND_NEXT
    jr z, .keep
    xor a, a
    ld [_carets], a         ;// another search drops the kept selections (src/editor/carets.asm)
    jr .kept
.keep:
    push bc
    call _CaretPush         ;// Ctrl+D keeps the selection
    pop bc
.kept:
    ld hl, _cursor
    ld a, [_selecting]
    or a, a
    jr z, .other            ;// no selection: the cursor
    ld hl, _anchor
.other:
    ld a, [hl+]
    ld h, [hl]
    ld l, a
    push hl                 ;// context[2]
    ld hl, _cursor
    ld a, [hl+]
    ld h, [hl]
    ld l, a
    push hl                 ;// context[1]
    ld b, 0
    push bc                 ;// context[0]: the mode
    ld hl, sp+0
    ld a, l
    ld [_module_context], a
    ld a, h
    ld [_module_context + 1], a
    ld de, S_FIND_PATH
    call _Str
    ld d, b
    ld e, c
    ld a, MODULE_FIND
    call _RunModule
    add sp, 6
    or a, a
    call nz, _ShowModuleError ;// a = the result
    call _PanelClose        ;// (if the module didn't: the bars and keyboard as they were)
    call _CaretFound        ;// (none kept: nothing)
    ld a, 1
    ld [_dirty], a
    ret
  __endasm;
}

// ModInput: a key after a frame, typed (BC = KBPopEvent's) or from the pad (KB_MOD_PAD, A held is Shift), the
// on-screen keyboard's (Select shows it); 0 for none. The text is rendered again first if the layout changed (the
// panel, the keyboard: SetRows) or ModType edited it while a text field is up, and the cursor goes back to it
unsigned int ModuleAPIInput(void) __naked {
  __asm
    ld a, [_panel_state]    ;// (src/ui/panel.h: a text field's, FIND.MOD's)
    add a, a                ;// PANEL_OPEN
    jr nc, .drawn
    ld a, [_dirty]
    ld hl, _render_text
    and a, [hl]
    jr z, .drawn
    call _Refresh
    xor a, a
    ld [_dirty], a
    ld [_edited], a
.drawn:
    call _EditorDraw
    call _FieldCaret
    call _WaitFrame
    call _KBPopEvent
    ld a, b
    or a, c
    ret nz
	call _PadKey
    ld c, a
    ld b, a
    or a, a
    ret z
    ld a, [_pad_mods]
    or a, KB_MOD_PAD
    ld b, a
    ret
  __endasm;
}

// ModGoto: DE = pos, C = length, B = flags: pos to pos + length selected, the cursor at its end, and on screen
// (FIND_TOP: its row at the top, else scrolled to as the cursor is; FIND_QUIET: not drawn, for ModType)
void ModuleAPIGoto(unsigned int pos, unsigned int length_flags) __naked {
  (void)pos;
  (void)length_flags;
  __asm
    ld hl, _anchor
    ld a, e
    ld [hl+], a
    ld [hl], d
    ld a, c
    add a, e
    ld [_cursor], a
    ld a, d
    adc a, 0
    ld [_cursor + 1], a
    xor a, a
    ld [_undo_merge], a     ;// each replacement an undo step of its own
    ld a, c
    or a, a
    jr z, .selected
    ld a, 1
.selected:
    ld [_selecting], a
    xor a, a
    ld [_column], a         ;// not a column selection
    bit 1, b                ;// FIND_QUIET
    ret nz
    bit 0, b                ;// FIND_TOP
    jr z, .refresh
    ld hl, _top
    ld a, e
    ld [hl+], a
    ld [hl], d
.refresh:
    xor a, a
    ld [_dirty], a          ;// (ModInput's Refresh: this is it)
    ld [_edited], a
	jp _Refresh
  __endasm;
}
