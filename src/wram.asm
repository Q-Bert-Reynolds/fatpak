SECTION "Gloval Vars", WRAM0

; labels that start with an underscore are available in C using extern
; labels without the underscore are not available in C

_data_loaded:: DB;the data file is in PSRAM (DATA_BLOCK)
sgb_from_window:: DB;_sgb_VRAMTransfer's source is PSRAM blocks
_swap_dirty:: DB;the text, clipboard or settings changed since the swap file was written

SECTION "Stack", WRAM0
stack_top: DS STACK_SIZE
stack_bottom:

SECTION "Buffers", WRAMX[$D000]
; The GB renderer and wide logical rows are mutually exclusive. Keep the first
; 3072 bytes available to wide-module BSS save/restore in either layout.
UNION
_tile_buffer::
tile_buffer::       DS BUFFER_SIZE
win_buffer::        DS 256;PSRAM staging, and the GBC accent plane
tile_attrs::        DS TB_ROWS*TB_STRIDE
                    DS (-@) & 15
_render_dma_buffer::
render_dma_buffer:: DS TB_WIDTH*2
block_states::      DS (TB_ROWS+1)*2
render_glyph::      DS 8
row_font::          DS TB_ROWS+1
_block_map_rows::
block_map_rows::    DS TB_ROWS+1
block_accents::     DS TB_ROWS+1
block_sel::         DS (TB_ROWS+1)*2
block_box::         DS TB_ROWS+1
block_hashes::      DS (TB_ROWS+1)*2;the characters each block shows, hashed (render.asm)
sgb_pal_map::       DS 8;SGB at 160x144: the SGB palette (0-3) each of the theme's 8 is drawn in (src/sgb/attributes.asm)
sgb_attr_sent::     DS SGB_ATTR_PAIRS*2;and the hash of each pair of screen rows' attributes as last sent
                    DS (-@) & 255
cmd_buffer::        DS $1A0;bitmap/masks/palettes and dim plane, both page-aligned
sgb_attr_rows::     DS TB_ROWS*5;SGB at 160x144: each block's 20 palettes, 2 bits each (screen rows while a module has the BG)
                    DS MODULE_BSS+MODULE_BSS_SIZE-@
gb_row_offsets::    DS 32*2;past the wide modules' BSS: their ModText draws rows
NEXTU
                   DS MODULE_BSS_SIZE;the wide modules' BSS (rows are in PSRAM: geometry.asm's RowStage)
wide_staging::     DS MAX_ROW_STRIDE*2;the PSRAM row being worked on
wide_row_offsets:: DS 32*2
wide_scratch::     DS 32;PSRAM staging while the GB bitmap renderer is absent
ENDU
; Rows' tables, MAX_SCREEN_ROWS (512x448's) of each in either layout
_tb_row_starts::    DS (MAX_SCREEN_ROWS+1)*2;start of each rendered row, then _tb_bottom (text_buffer.asm)
_tb_row_counts::    DS MAX_SCREEN_ROWS;characters drawn in each rendered row
wide_row_hashes::   DS MAX_SCREEN_ROWS*2;the fullscreen client's: each row as last sent
_tb_row_states::
tb_row_states::     DS (MAX_SCREEN_ROWS+1)*2
tb_state::          DS 2;lexer state (see TBLex)
tb_next_state::     DS 2;after the character TBLex looked at
tb_space_state::    DS 2;after the last space, a wrapped word starts there
tb_sync_end::       DS 2
tb_attr::           DB
tb_row_head::       DB;heading level of the row TBScanRow scanned
_tb_lang::          DB;LANG_*, how text is styled
tb_lex_pos::        DW;the char TBLexCode is at
tb_word::           DS KEYWORD_MAX;the word TBPeekWord looks up
tb_word_len::       DB
tb_checks::         DS 64;C comment state every 1KB (TBCheckState)
tb_checks_last::    DB
tb_check_end::      DW
tb_check_pos::      DW
tb_check_state::    DB
_str_buffer::
str_buffer::        DS STR_BUFFER_SIZE;(tests' scratch)
_render_spans::     DS RENDER_SPANS * 3;screen row ($FF: none), first, end, as render_sel's (src/ui/render.asm)
col_lo::            DB;src/editor/column.asm's, during a call: the block's columns, col_lo <= col_hi
col_hi::            DB
col_down::          DB;nonzero if the anchor is above the cursor
col_key::           DB;the key, or the row
col_join::          DB;nonzero once an edit was made: the rest are undone with it
col_first::         DW;the first line's start
col_start::         DW;the line's start
col_last::          DW;the last line's start (after col_start: ColBlock, ColumnHighlight)
col_pos::           DW;the block's part of the line, [col_pos, col_end)
col_end::           DW
col_lines::         DW;line feeds left to the last line
col_clip::          DW;Ctrl+V: the clipboard's next line, and its length
col_clip_length::   DW
_name_buffer::
name_buffer::       DS NAME_BUFFER_SIZE
_module_dir::       DW;ModFile/ModLoad's folder when a host sets it, else file_dir (src/modules/runtime.c); WRAM0 is full
_grid_rows::        DB;ModGrid's: the text rows pinned at the top (the window's), and (src/ui/panel.c)
_grid_gutter::      DB;the tiles at each text row's right drawn like the bars
_grid_pin::         DB;the rows pinned in this layout (Layout: grid_rows at 160x144, else 0)
render_gutter_at::  DB;the row's first gutter tile, LOW(render_mask)-based, $FF none: GBC/SGB give it THEME_BARS's palette
ASSERT tile_buffer == MODULE_BSS
ASSERT HIGH(sgb_pal_map) == HIGH(sgb_pal_map + 7)
ASSERT gb_row_offsets >= MODULE_BSS+MODULE_BSS_SIZE
ASSERT wide_row_offsets >= MODULE_BSS+MODULE_BSS_SIZE
ASSERT wide_staging >= MODULE_BSS+MODULE_BSS_SIZE
ASSERT LOW(win_buffer) == 0
ASSERT LOW(cmd_buffer) == 0
ASSERT render_dma_buffer % 16 == 0
ASSERT @ <= $DF90, "buffers must leave room for strings, mouse and module state"
