// On-screen keyboard state, selection and joypad editing.
#include "osk.h"
#include "editor.h"
#include "state.h"
#include "text_buffer.h"
#include "view.h"
#include "../input.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../sgb/client.h"
#include "../ui/panel.h"

unsigned char osk_blocks[PANEL_MAX]; // blocks the panel's rows use: the text fields', then the keyboard's (src/ui/panel.c)
unsigned char osk_shown;
unsigned char osk_layer;
unsigned char osk_x;
unsigned char osk_y;
unsigned char pad_mods; // modifiers synthesized by PadKey

void OSKToggle(void) {
  osk_shown = !osk_shown;
  PanelLayout();
}

void OpenKeyboard(void) {
  if (!osk_shown) OSKToggle();
}

#define SHIFT_DOUBLE_TAP 30 // frames: a second shift tap this soon locks capitals

static unsigned char shift_timer; // frames left for a double tap, counted down by PadKey
static unsigned char field_tap; // A pressed in a field, no D-pad yet: Enter when it's let go

// Only the keyboard rows change, so draw them now: the editor doesn't need a
// Refresh, and modal prompts (AskName) don't draw until a key is typed.
static void SetOSKLayer(unsigned char layer) {
  osk_layer = layer;
  if (!(sys_info & SYS_INFO_SGBFS)) OSKDraw(osk_layer, tb_rows + FIELD_ROWS);
  EditorDraw();
}

// Like phone keyboards: tap for one capital, double tap for caps lock, tap again to release.
static void PressShift(void) {
  if (osk_layer == OSK_SHIFT && shift_timer) SetOSKLayer(OSK_CAPS);
  else if (osk_layer == OSK_SHIFT || osk_layer == OSK_CAPS) SetOSKLayer(OSK_LOWER);
  else {
    SetOSKLayer(OSK_SHIFT);
    shift_timer = SHIFT_DOUBLE_TAP;
  }
}

// Bottom-row actions follow the inline terminal's controls. Keep the same
// character layers and one-shot shift behavior as the editor.
unsigned char OSKPress(void) __naked {
  __asm
    ld a, [_osk_y]
    cp a, OSK_ROWS - 1
    jr nz, .letter
    ld a, [_osk_x]
    or a, a
    jr nz, .symbols
    call _PressShift
    jr .none
.symbols:
    dec a
    jr nz, .action
    ld a, [_osk_layer]
    cp a, OSK_SYMBOLS
    ld a, OSK_LOWER
    jr z, .layer
    ld a, OSK_SYMBOLS
.layer:
    call _SetOSKLayer
.none:
    xor a, a
    ret
.action:
    inc a
    ld e, a
    ld d, 0
    ld hl, .keys
    add hl, de
    ld a, [_panel_state]
    and a, PANEL_INLINE
    jr z, .key
    ld a, e
    cp a, 2
    ld a, KEY_TAB
    ret z
    ld a, e
    cp a, OSK_COLS - 3
    ld a, KEY_PAGE_UP
    ret z
    ld a, e
    cp a, OSK_COLS - 2
    ld a, KEY_PAGE_DOWN
    ret z
.key:
    ld a, [hl]
    ret
.letter:
    add a, a
    ld e, a
    add a, a
    add a, a
    add a, e
    ld hl, _osk_x
    add a, [hl]
    ld e, a
    ld a, [_osk_layer]
    call _OSKGetKey
    push af
    ld a, [_osk_layer]
    cp a, OSK_SHIFT
    jr nz, .typed
    ld a, OSK_LOWER
    call _SetOSKLayer
.typed:
    pop af
    ret
.keys:
    db 0, 0, KEY_MENU, ' ', ' ', ' ', ' ', KEY_UNDO, KEY_REDO, KEY_ENTER
  __endasm;
}

void OSKTerminalRow(char* row) __naked {
  (void)row;
  __asm
    ld a, [_panel_state]
    and a, PANEL_INLINE
    ret z
    ld hl, 4
    add hl, de
    ld [hl], 9; //tab glyph (RGBDS character maps do not map a literal tab)
    ld hl, 14
    add hl, de
    ld [hl], 31; //up arrow
    inc hl
    inc hl
    ld [hl], 30; //down arrow
    ret
  __endasm;
}

void OSKMove(unsigned char held) {
  if (held & PADF_UP) osk_y = osk_y ? osk_y - 1 : OSK_ROWS - 1;
  else if (held & PADF_DOWN) osk_y = osk_y == OSK_ROWS - 1 ? 0 : osk_y + 1;
  if (held & PADF_LEFT) osk_x = osk_x ? osk_x - 1 : OSK_COLS - 1;
  else if (held & PADF_RIGHT) osk_x = osk_x == OSK_COLS - 1 ? 0 : osk_x + 1;
  OSKSelect(osk_x, osk_y);
}

unsigned char PadKey(void) {
  unsigned char pressed = PadPressed();
  unsigned char held;
  pad_mods = 0;
  if (shift_timer) --shift_timer; // once per frame: the editor and AskName call this every frame
  if (pressed & PADF_SELECT) {
    OSKToggle();
    if (panel_state & PANEL_OPEN) return KEY_LAYOUT; // (a module's fields moved)
  }
  if (pressed & PADF_START) return KEY_MENU;
  
  held = DpadRepeat(pressed);
  if (osk_shown && OSK_HAS_PAD()) {
    if (pressed & PADF_A) return OSKPress();
    if (pressed & PADF_B) return KEY_BACKSPACE;
    if ((held & PADF_UP) && !osk_y && FIELD_ROWS) { // up off the keyboard: the fields have the pad (KEY_UP)
      panel_state &= ~PANEL_KEYS;
      OSKShow(0);
      return KEY_UP;
    }
    OSKMove(held);
    return KEY_NONE;
  }
  if (FIELD_ROWS || (panel_state & PANEL_INLINE)) { // fields: B deletes; inline terminal: B scrolls. Tap A enters, hold A + D-pad selects
    if (FIELD_ROWS && (pressed & PADF_B)) return KEY_BACKSPACE;
    if (pressed & PADF_A) field_tap = 1;
    if (button_state & (PADF_UP | PADF_DOWN | PADF_LEFT | PADF_RIGHT)) field_tap = 0;
    else if (field_tap && !(button_state & PADF_A)) {
      field_tap = 0;
      return KEY_ENTER;
    }
  }
  else field_tap = 0;

  if (button_state & PADF_B) {
    if (button_state & PADF_UP) return KEY_PAGE_UP;
    if (button_state & PADF_DOWN) return KEY_PAGE_DOWN;
    if (button_state & PADF_LEFT) return KEY_HOME;
    if (button_state & PADF_RIGHT) return KEY_END;
  }

  if (button_state & PADF_A) pad_mods = KB_MOD_SHIFT;
  if (held & PADF_UP) return KEY_UP;
  if (held & PADF_DOWN) return KEY_DOWN;
  if (held & PADF_LEFT) return KEY_LEFT;
  if (held & PADF_RIGHT) return KEY_RIGHT;
  return KEY_NONE;
}
