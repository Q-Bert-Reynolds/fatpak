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

unsigned char OSKPress(void) {
  unsigned char key;
  if (osk_y == OSK_ROWS - 1) {
    if (osk_x == 0) PressShift();
    else if (osk_x == 1) SetOSKLayer(osk_layer == OSK_SYMBOLS ? OSK_LOWER : OSK_SYMBOLS);
    else if (osk_x == 2) return KEY_MENU;
    else if (osk_x == OSK_COLS - 3) return KEY_UNDO;
    else if (osk_x == OSK_COLS - 2) return KEY_REDO;
    else if (osk_x == OSK_COLS - 1) { // shifted, in the panel's replace field: Shift+Enter (FIND.MOD's REPLACE ALL)
      if ((panel_state & PANEL_REPLACE) && (osk_layer == OSK_SHIFT || osk_layer == OSK_CAPS)) {
        pad_mods = KB_MOD_SHIFT;
        if (osk_layer == OSK_SHIFT) SetOSKLayer(OSK_LOWER);
      }
      return KEY_ENTER;
    }
    else return ' ';
    return KEY_NONE;
  }
  key = OSKGetKey(osk_layer, (osk_y << 3) + (osk_y << 1) + osk_x);
  if (osk_layer == OSK_SHIFT) SetOSKLayer(OSK_LOWER); // shift is one shot, caps lock stays
  return key;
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
  if (pressed & PADF_SELECT) OSKToggle();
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
  if (FIELD_ROWS) { // the fields have the pad: B deletes, a tap of A is Enter (A held with the D-pad selects)
    if (pressed & PADF_B) return KEY_BACKSPACE;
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
