// The panel under the text: a module's text fields, then the on screen keyboard (panel.h). ModPanel opens,
// changes and closes it (ABI 18); ModField, which puts a field's selection and the cursor in its row, is in
// src/editor/editor.asm.
#include "../modules/runtime.h"
#include "panel.h"
#include "render.h"
#include "screen.h"
#include "../editor/osk.h"
#include "../editor/editor.h"
#include "../editor/state.h"
#include "../editor/text_buffer.h"
#include "../editor/view.h"
#include "../keyboard/keyboard.h"
#include "../sgb/client.h"
#include "../input.h"

extern void TerminalCursor(unsigned char underline); // tile 0, restored when the inline panel closes

#define PANEL_BLOCK        9 // the panel's blocks if it can't have the rows' it covers (PanelBlocks), 9 to 15
#define KB_TYPE_NONE       0 // kb_type (src/keyboard/keyboard.asm): no keyboard, the pad types with the OSK
#define KB_TYPE_SNES_ONLY  5 // the SGB's SNES mouse without a keyboard

unsigned char PanelRows(void) {
  if (sys_info & SYS_INFO_SGBFS) return 0; // (the keyboard floats over the text there)
  return FIELD_ROWS + (osk_shown ? OSK_ROWS : 0);
}

// the panel takes the blocks of the text rows it hides, the rows that stay keep theirs. If it would cover the
// cursor the text scrolls up (the ring rotates, so those rows keep their blocks too). The bars' blocks can't be
// taken, they'd clash when shown (then the panel uses 9-15 and Refresh scrolls). tb_rows is every text row's, n the panel's
void PanelBlocks(unsigned char n) {
  unsigned char i, j, row, length = tb_rows + render_gbc, rows = tb_rows - n, shift = 0;
  if (render_text && tb_found_row != 0xFF && tb_found_row >= rows) shift = tb_found_row - rows + 1;
  row = rows + shift; // hidden: the rows below the ones that stay, then the ones scrolled off the top
  for (j = 0; j < n; ++j) {
    if (row == tb_rows) row = 0;
    i = ring_pos + row;
    if (i >= length) i -= length;
    osk_blocks[j] = ring_blocks[i];
    if (osk_blocks[j] == HEADER_BLOCK || osk_blocks[j] == STATUS_BLOCK) {
      for (j = 0; j < n; ++j) osk_blocks[j] = PANEL_BLOCK + j;
      return;
    }
    ++row;
  }
  if (!shift) return;
  ring_pos += shift;
  if (ring_pos >= length) ring_pos -= length;
  ring_top = (ring_top + shift) & (BG_MAP_ROWS - 1);
  top = tb_row_starts[shift];
}

// every block back in the text's ring first, so a panel that grows (the fields under the keyboard) picks again
void PanelLayout(void) {
  unsigned char n = PanelRows();
  if (!(sys_info & SYS_INFO_SGBFS)) {
    bars = bars_on | (module_busy == 2); // (the browser keeps its bars: SEARCH.MOD's find bar)
    tb_rows = screen_rows - (bars << 1);
    Layout();
    if (n) PanelBlocks(n);
  }
  if (panel_state & PANEL_INLINE) NoHighlight(); // rows becoming keys must lose their text selection
  SetRows();
}

void PanelClose(void) {
  if (!(panel_state & PANEL_OPEN)) return;
  if (panel_state & PANEL_INLINE) { TerminalCursor(0); osk_shown = 0; }
  panel_state = 0;
  field_caret[0] = 0;
  if (panel_saved & 1) bars_on = 0;
  if (panel_saved & 2) osk_shown = 0;
  PanelLayout();
}

// ModPanel(state): PANEL_FIELDS rows (0 closes the panel), PANEL_KEYS. Opening it shows the bars (full screen ends)
// and, without a keyboard or when the pad opened it (input_keys), the OSK, until it closes. Returns PANEL_ROWS (the
// fields have rows), PANEL_OSK (the keyboard is shown) and PANEL_INPUT_KEYS (the last input was the keyboard)
unsigned char ModuleAPIPanel(unsigned char state) {
  unsigned char old = panel_state, rows = state & PANEL_FIELDS;
  if (!rows) {
    PanelClose();
    return 0;
  }
  if ((sys_info & SYS_INFO_SGBFS) || (state & PANEL_INLINE)) rows = 0;
  if (!(old & PANEL_OPEN)) {
    panel_saved = 0;
    if (state & PANEL_INLINE) TerminalCursor(1);
    if (state & PANEL_VIEW) goto opened; // (read only: as the screen is)
    if (!bars_on && !(state & PANEL_INLINE)) {
      bars_on = 1;
      panel_saved = 1;
    }
    if ((kb_type == KB_TYPE_NONE || kb_type == KB_TYPE_SNES_ONLY || !input_keys) && !osk_shown) {
      osk_shown = 1;
      panel_saved |= 2;
    }
  }
opened:
  panel_state = PANEL_OPEN | rows | (state & (PANEL_KEYS | PANEL_INLINE));
  if (!(old & PANEL_OPEN) || rows != (old & PANEL_FIELDS)) PanelLayout();
  else if (osk_shown && !(sys_info & SYS_INFO_SGBFS) && ((old ^ panel_state) & PANEL_KEYS)) {
    OSKSelect(osk_x, osk_y);
    OSKShow(OSK_HAS_PAD());
  }
  return (rows ? PANEL_ROWS : 0) | (osk_shown ? PANEL_OSK : 0) | (input_keys ? PANEL_INPUT_KEYS : 0);
}

// ModGrid(rows, gutter) (ABI 19, CSVVIEW's column header and row numbers): the first rows text rows stay put in
// the window at 160x144 while the rest scroll under them (Layout, src/ui/scrollbar.asm's RenderWindowRows), and
// each text row's last gutter tiles are drawn like the bars (src/ui/render.asm's RenderSelectionMask); 0, 0 ends it
void ModuleAPIGrid(unsigned char rows, unsigned char gutter) {
  grid_rows = rows;
  grid_gutter = gutter;
  PanelLayout();
  EditorRedraw();
}

static void CaretStyle(unsigned char row, unsigned char column) {
  row += render_text_top;
  field_caret[0] = row + ((panel_state & PANEL_INLINE) ? 1 : 0); // fullscreen row zero needs a nonzero sentinel
  EditorInvertCursor(column == render_sel[row << 1] && column != render_sel[(row << 1) + 1]);
}

// ABI 20: background-row sprite caret; font-page reads need host-owned text.
void ModuleAPICaret(unsigned char row, unsigned char column) {
  char copy[MAX_ROW_STRIDE + 1];
  char* text;
  unsigned char i = 0;
  if (row >= tb_rows || column >= screen_stride) {
    field_caret[0] = 0;
    EditorShowCursor(0);
    return;
  }
  CaretStyle(row, column);
  text = RowAddress(row);
  while (i < column && text[i]) { copy[i] = text[i]; ++i; }
  copy[i] = 0;
  field_caret[1] = font == FONT_MONO ? (screen_cells ? i << 2 : i << 3) : RenderTextWidth(copy);
  FieldCaret();
}
