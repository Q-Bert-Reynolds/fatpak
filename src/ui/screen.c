// Shared row buffers, screen layout and scrolling ring.
#include "screen.h"
#include "../editor/osk.h"
#include "../editor/text_buffer.h"
#include "render.h"
#include "footer.h"
#include "panel.h"

unsigned char ring_top; // BG map row of text row 0
unsigned char ring_pos; // index in ring_blocks of text row 0's block
unsigned char ring_blocks[GB_MAX_ROWS + 1]; // blocks text rows use (the GB renderer's: Layout fills them only for it)
unsigned char map_blocks[BG_MAP_ROWS + WIN_MAP_ROWS]; // block each BG map row, then window map row, shows, 0xFF = none
unsigned char bars; // bars are shown now (not in menus)
unsigned char font;

static unsigned char IsOSKBlock(unsigned char block, unsigned char rows) { // one of the panel's rows'
  unsigned char i;
  for (i = 0; i < rows; ++i) if (osk_blocks[i] == block) return 1;
  return 0;
}

// sets each screen row's block, tile_buffer row and font. Text rows show BG map rows from ring_top
// (scrolled with SCY), drawn into the blocks left by the bars and the on screen keyboard, in a ring
// starting at ring_pos. The rows below and above them (bars, keyboard) keep their own blocks in
// window map rows (RenderStage lays them out: src/ui/scrollbar.asm's RenderWindowRows), so they stay put
// while the text scrolls. Stages SCY and LCDC (RenderStage), applied at line 144
// On GBC the ring has a spare block (18) for the row scrolling in or out (see src/ui/render.asm)
// Text row 0 keeps its block, so rows that keep theirs aren't drawn again
// ModGrid's pinned rows (grid_pin) are text rows too, but in the window with their own block, like the bars
static unsigned char pinned_block;
void Layout(void) {
  unsigned char row, line, block, map_row, i = 0, osk = screen_rows - (bars << 1) - tb_rows; // the panel's rows (src/ui/panel.h)
  unsigned char length, first = ring_blocks[ring_pos];
  grid_pin = screen_rows == TB_ROWS && grid_rows < tb_rows ? grid_rows : 0;
  length = tb_rows - grid_pin + render_gbc;
  pinned_block = 0xFF;
  if (screen_rows == TB_ROWS) for (block = 0; block < screen_rows + render_gbc; ++block) {
    if (bars && (block == HEADER_BLOCK || block == STATUS_BLOCK)) continue;
    if (osk && IsOSKBlock(block, osk)) continue;
    if (grid_pin && pinned_block == 0xFF) { pinned_block = block; continue; } // (one pinned row)
    if (block == first) ring_pos = i;
    ring_blocks[i++] = block;
  }
  if (ring_pos >= length) ring_pos = 0;
  i = ring_pos;
  render_pending = 0;
  render_text_top = bars;
  for (row = 0; row < screen_rows; ++row) {
    line = row - bars;
    if (line < grid_pin) { // in the window, put
      block = pinned_block;
      map_row = BG_MAP_ROWS;
      render_row_fonts[row] = font;
    }
    else if (line < tb_rows) {
      block = ring_blocks[i];
      if (++i == length) i = 0;
      map_row = (ring_top + line - grid_pin) & (BG_MAP_ROWS - 1);
      render_row_fonts[row] = font;
    }
    else {
      map_row = BG_MAP_ROWS; // (RenderStage's)
      if (bars && (!row || row == screen_rows - 1)) {
        block = row ? STATUS_BLOCK : HEADER_BLOCK;
        line = row ? STATUS_LINE : HEADER_LINE;
        render_row_fonts[row] = FONT_VWF;
      }
      else { // the panel: the fields' rows, then the keyboard's
        block = osk_blocks[line - tb_rows];
        render_row_fonts[row] = line - tb_rows < FIELD_ROWS ? FONT_VWF : FONT_MONO;
      }
    }
    render_row_lines[row] = line;
    if (screen_rows == TB_ROWS) {
      render_row_blocks[row] = block;
      if (map_row < BG_MAP_ROWS && (map_blocks[map_row] != block || block_map_rows[block] != map_row)) { // a block can still be listed in a map row it left
        map_blocks[map_row] = block;
        RenderSetMapRow(map_row, block);
      }
    }
  }
  render_pending_scy = (ring_top - bars - grid_pin) << 3;
  if (screen_rows == TB_ROWS) RenderStage();
}

// scrolls the screen one row with SCY (dir 1 = down), the block leaving the screen draws the new row
void ScrollRing(unsigned char down) {
  unsigned char length = tb_rows - grid_pin + render_gbc;
  if (down) {
    ring_pos = ring_pos == length - 1 ? 0 : ring_pos + 1;
    ring_top = (ring_top + 1) & (BG_MAP_ROWS - 1);
  }
  else {
    ring_pos = ring_pos ? ring_pos - 1 : length - 1;
    ring_top = (ring_top - 1) & (BG_MAP_ROWS - 1);
  }
  Layout();
}

void ScrollRows(unsigned char down) {
  ScrollRing(down);
  tb_ScrollRows(down);
}

// no selection, the bars are drawn selected
void NoHighlight(void) {
  unsigned char i;
  for (i = 0; i < (unsigned char)(screen_rows * 2); ++i) render_sel[i] = 0;
  for (i = 0; i < RENDER_SPANS * 3; ++i) render_spans[i] = 0xFF;
  if (bars) render_sel[1] = render_sel[(unsigned char)((screen_rows << 1) - 1)] = 0xFF;
  for (i = 0; i < FIELD_ROWS; ++i) { // the panel's fields keep theirs (ModField)
    render_sel[(render_text_top + tb_rows + i) << 1] = field_sel[i << 1];
    render_sel[((render_text_top + tb_rows + i) << 1) + 1] = field_sel[(i << 1) + 1];
  }
}

void ClearScreen(void) {
  unsigned char row;
  for (row = 0; row < screen_rows; ++row) DrawRow(row, 0, "");
}
