;Draws rows of characters from tile_buffer (TB_STRIDE per row) as pixels, so fonts can have
;any width. Every screen cell has its own tile: 360 tiles is more than the background can
;address at once, so an LCD interrupt switches between $8000 and $8800 tile data partway down.
;Rows draw into 18 blocks of 20 tiles. Text rows use a ring of blocks in the BG map, scrolling a
;row rotates the ring by one (SCY moves 8 pixels and only the new row is drawn). The file name bar,
;the on screen keyboard and the status bar keep their own blocks and are shown by the window, so
;they stay put when the text scrolls (see Layout in ui/screen.c and RenderStage; with the mouse's scroll bar the
;window is on every line, at the track on the text rows: src/ui/scrollbar.asm). Blocks between the $8000 only and $8800 only
;blocks use tiles both modes share, so a switch can happen anywhere in them (the PS/2 interrupt
;can delay it).
;   blocks 0-5    tiles 2-121     $8000 mode only (tiles 0 and 1 are sprites)
;   tile 122      mouse pointer (sprites 0 and 1 retain tiles 0 and 1), 123 the scroll bar's thumb (sprite 3)
;   tile 127      the scroll bar's track (window column 0), and tile 383, its $8800 mode index (src/ui/scrollbar.asm)
;   blocks 6-8    tiles 128-187   either mode
;   blocks 9-14   tiles 256-375   $8800 mode only
;   blocks 15-17  tiles 188-247   either mode
;Screen row r draws tile_buffer row render_row_lines[r] into block render_row_blocks[r] with font
;render_row_fonts[r]. Mode switches and window changes are staged by RenderStage and applied
;with SCY at line 144.
;A box (menus) can be drawn over rows: render_box_* set its screen rows, pixel x and width, and
;its text, BOX_STRIDE chars per line in the variable width font, the selected row is highlighted.
;Its first and last rows are half rows with the top and bottom border, text goes in the rows between.
;Glyphs are drawn into render_bitmap (ink), and also into render_dim or render_accent (GBC) for text
;whose look (style_looks, the theme's: src/ui/theme.asm) has dim or accent ink. RenderEncode makes the 2bpp tiles: ink is color 3 on
;color 0, dim ink color 2, accent ink color 1. DMG inverts selected pixels (both bitplanes, dim ink
;turns light grey), SGB and GBC highlight them: unselected pixels get color 1 and accent ink becomes
;color 3. Raw button icons retain colors 1 and 2 through these masks on all models.
;On GBC a tile with a char whose look has a palette uses it (written to the map attributes with
;the row, RenderWritePalettes), other tiles and selected ones the row's (render_base_pal: the text's
;look's, the bars' in the header and footer; its color 1 is the highlight); the header and footer use THEME_BARS's look
;(render_bar: palette, ink, bold; their widths stay the font's). See ThemeApply.
;
;C functions (src/ui/render.h)
;   SetFont                     a = font, sets _font_widths and redraws rows using it (markdown code
;                               is drawn with FONT_FIXED in any font, see RenderGlyph)
;   EditorDraw                  draws the screen rows whose characters, font or selection changed
;   EditorRedraw                forgets which rows are drawn so EditorDraw redraws all of them
;   RenderRawRow                a = screen row, de = 20 raw 2bpp tiles: draws them over the row (TILEVIEW.MOD)
;   RenderSetMapRow             a = BG map row (32 and up are window map rows), e = block, points the map row at the block's tiles
;   RenderStage                 stages LCDC changes for render_row_blocks, render_text_top and tb_rows
;   RenderTextWidth             de = text (0 ends it), returns its width in the variable width font in a


DEF RENDER_BLOCKS EQU TB_ROWS+1;block 18 is GBC only, the text ring's spare for smooth scrolling
DEF GBC_BANK1_BLOCK EQU 12;GBC: blocks 0-11 are tiles 128-367 of VRAM bank 0, 12-18 tiles 128-267 of bank 1
DEF SCROLL_STEP EQU 2;GBC: pixels SCY moves a frame
DEF RENDER_EVENTS EQU 6;LCDC changes per frame: 2 for the window (or its WX, WIN_TRACK), the rest for tile data mode switches

SECTION "Font Widths", WRAM0, ALIGN[8]
_font_widths:: DS 256;current font's widths, used to wrap rows

SECTION "Render WRAMX", WRAMX;WRAM0 is full
_raw_palettes:: DW;RenderRawRow: TB_COLS GBC palettes (THEME.MOD's swatches), 0 for its own grey (RAW_PALETTE)
render_bar: DB;1: the row is the header or footer (THEME_BARS's look)
render_looks: DB;1: the row's chars have looks (render_styled or render_bar)
render_base_pal: DB;GBC: the row's palette, for its plain and selected tiles (THEME_BARS's or STYLE_TEXT's look's)

SECTION "Render Vars", WRAM0
render_row: DB
render_row_font: DB
render_src: DW
render_glyphs: DW
render_widths: DW
render_line: DB;tile_buffer row RenderRow draws
render_styled: DB;1 = a text row, widths and styles come from tile_attrs
render_keyboard_edge: DB;$80 on the last text row above the keyboard
render_attr: DB;style of the char RenderGlyph draws
render_head: DB;heading font: 1-4, 0 = none
font_bold_widths:: DB;page of the current font's bold widths (styled_widths.asm)
render_look: DB;the look (style_looks) of the char RenderGlyph draws
render_inked: DB;bit 0: dim plane, bit 1: accent plane, bit 2: unstyled 2bpp icons, bit 3: GBC palettes set
render_highlight: DB;1 on SGB and GBC: selected pixels are highlighted, not inverted
_render_text:: DB;1 = rows below tb_rows are TBScanRow's text (styled by tile_attrs), 0 = the file browser and help draw their own
render_x: DB
render_w: DB
draw_row: DB
render_block: DB
_render_row_blocks:: DS GB_MAX_ROWS;block each screen row draws into (the GB renderer's)
_render_row_lines:: DS MAX_SCREEN_ROWS;tile_buffer row each screen row shows
_render_row_fonts:: DS MAX_SCREEN_ROWS;font each screen row uses
_render_text_top:: DB;screen row of text row 0
render_top_lcdc: DB;LCDCF_BG8000 and LCDCF_WINON at the top of the screen
render_event_count: DB
render_events: DS RENDER_EVENTS*2;LY, LCDC bits from there on
render_event_index: DB
_render_pending:: DB;set after staging a scroll, cleared at line 144 when it's applied
_render_pending_scy:: DB
render_pending_wy: DB
render_pending_anim: DB;GBC: scroll to the staged SCY a few pixels a frame
render_target_scy: DB;SCY the screen is scrolling to
_render_cpu_copy:: DB;1 during launch or after warm return: CPU tile copies instead of HDMA
_render_gbc:: DB;1 on GBC: no tile data mode switches, smooth scrolling, rows sent with HDMA
render_pending_lcdc: DB;staged render_top_lcdc, render_event_count and render_events, in that order
render_pending_count: DB
render_pending_events: DS RENDER_EVENTS*2
stage_mode: DB;RenderStage
stage_win: DB
stage_shared: DB;first of the rows since the last one that needs a mode, $FF = none
render_map_row: DS TB_COLS
_render_sel:: DS MAX_SCREEN_ROWS*2;selected columns of each screen row (first, end), end $FF = right edge, first = end for none
render_sel_first: DB
render_sel_end: DB
render_sel_x: DB
render_sel_end_x: DB
_render_box_top:: DB;screen row, $FF = no box
_render_box_rows:: DB
_render_box_x:: DB
_render_box_w:: DB;pixels, including the border
_render_box_sel:: DB;selected row of the box
_render_box_gen:: DB;changed for each new box, so blocks drawn with an old one are drawn again
_render_frames:: DW;counted at each frame's VBlank line by the LCD interrupt (it stays on while a wide module runs)
_render_box_text:: DW
render_box_line: DB
render_box_count: DB
render_box_y: DB;lines of the row the box covers
render_box_h: DB

DEF render_bitmap EQUS "cmd_buffer";160 bytes, 20 tiles of 8 lines (1bpp), must start a page
DEF render_mask EQUS "(cmd_buffer+TB_WIDTH)";selected pixels of each tile, in the same page
DEF render_box_mask EQUS "(cmd_buffer+TB_WIDTH+TB_COLS)";the box's pixels of each tile
DEF render_pals EQUS "(cmd_buffer+TB_WIDTH+TB_COLS*2)";GBC: accent palette of each tile, in the same page
DEF render_dim EQUS "(cmd_buffer+$100)";pixels of dim ink, the page after render_bitmap
DEF render_accent EQUS "win_buffer";GBC: pixels of accent ink (win_buffer is only used between renders)

FIXED "Icon Renderer"

;A = icon index 0..10 (scripts/fonts.py's BUTTON_ICONS), C = character. Use the normal compositing planes:
;ink = occupied pixels, dim = color 2, accent = color 1 (FontVWFIconMasks). No palette changes.
RenderIcon:
  push af
  ld l, c
  ld h, 0
  add hl, hl
  add hl, hl
  add hl, hl
  ld de, FontVWFGlyphs
  add hl, de
  ld b, h
  ld c, l
  ld d, HIGH(render_bitmap)
  call RenderGlyphPlane
  pop af
  ld l, a
  ld h, 0
  add hl, hl
  add hl, hl
  add hl, hl
  ld de, FontVWFIconMasks
  add hl, de
  ld b, h
  ld c, l
  push bc
  ld a, 1
  ld d, HIGH(render_dim)
  call RenderUsePlane
  call RenderGlyphPlane
  pop hl
  ld de, 11*8
  add hl, de
  ld b, h
  ld c, l
  ld a, 2
  ld d, HIGH(render_accent)
  call RenderUsePlane
  call RenderGlyphPlane
  ld hl, render_inked
  set 2, [hl]
  ret

SECTION "Render HRAM", HRAM;WRAM0 is full
_render_background::;(tests)
render_background: DB;ModBackground: 1 while a module draws the BG map itself
render_text_scy: DB;then the text's SCY, back after
box_stash: DW;_BoxCells'
box_first: DB
box_last: DB
box_tile: DB
box_attr: DB
sgb_attr_frame:: DB;_render_frames' low byte at the last SGB attribute packet (src/sgb/attributes.asm)
sgb_packet_frame:: DB;and at the last of any packet the attributes wait for (the mouse bridge's ACK)

SECTION "Render ROM0", ROM0

RenderWindowGlyph:;a = data block, hl = glyph in the window, copies it to render_glyph, returns render_glyph in bc
  ld e, a
  ld a, [EDX_BLOCK];the text buffer's block
  ld c, a
  ld a, [EDX_BLOCK+1]
  ld b, a
  ld a, HIGH(DATA_BLOCK)
  ld [EDX_BLOCK+1], a
  ld a, e
  ld [EDX_BLOCK], a
  ld de, render_glyph
  push bc
  ld bc, 8
  call mem_Copy
  pop bc
  ld a, b
  ld [EDX_BLOCK+1], a;high byte first, then low, like the stock OS: the low byte write is what switches the window
  ld a, c
  ld [EDX_BLOCK], a
  ld bc, render_glyph
  ret

StyledWidth::;a = virtual fixed-width ID or VWF table page, c = char; preserves bc, de, hl
  cp a, 5
  jr nc, .variable
  cpl
  add a, 9
  ret
.variable
  push hl
  push de
  ld l, c
  ld a, [_data_loaded]
  and a
  jr z, .fallback
  ld a, [EDX_BLOCK]
  ld e, a
  ld a, [EDX_BLOCK+1]
  ld d, a
  ld a, HIGH(DATA_BLOCK + DATA_WIDTHS)
  ld [EDX_BLOCK+1], a;high byte first, then low, like the stock OS: the low byte write is what switches the window
  ld a, LOW(DATA_BLOCK + DATA_WIDTHS)
  ld [EDX_BLOCK], a
  ld h, HIGH(EDX_WINDOW)
  ld l, [hl]
  ld a, d
  ld [EDX_BLOCK+1], a
  ld a, e
  ld [EDX_BLOCK], a
  ld a, l
  pop de
  pop hl
  ret
.fallback;no data file: styled glyphs fall back to the resident VWF too
  ldh a, [loaded_bank]
  push af
  ld a, BANK(FontVWFWidths)
  SET_BANK
  ld h, HIGH(FontVWFWidths)
  ld a, l
  add a, LOW(FontVWFWidths)
  ld l, a
  ld a, h
  adc a, 0
  ld h, a
  ld l, [hl]
  pop af
  SET_BANK
  ld a, l
  pop de
  pop hl
  ret

_HeadingCharWidth::;a = heading level 1-4, e = char, returns its width in a
  add a, HIGH(HeadingWidths) - 1
  ld c, e
  jr StyledWidth

_SetFont::;a = font
  ld b, a
  cp a, FONT_FIXED
  ld a, HIGH(FixedBoldWidths)
  jr z, .setBold
  ld a, HIGH(VWFBoldWidths)
.setBold
  ld [font_bold_widths], a
  ldh a, [loaded_bank]
  push af
  ld a, BANK(FontVWFWidths)
  SET_BANK
  ld hl, FontVWFWidths
  ld a, [_screen_cells];512x448: whatever the font, a 4-pixel column a character (GeometryWide); the VWF's
  and a;widths put the cursor ahead of or behind its column (2026-11-26)
  ld a, 4
  jr nz, .fill
  ld a, b
  cp a, FONT_VWF
  jr z, .copy
  ld a, b
  and a
  ld a, 4
  jr nz, .fill
  ld a, [_screen_cells];the mono font: 8 pixels, a 4-pixel column at 512x448
  and a
  ld a, 4
  jr nz, .fill
  ld a, 8
.fill
  ld hl, _font_widths
  ld bc, 256
  call mem_Set
  jr .done
.copy
  ld de, _font_widths
  ld bc, 256
  call mem_Copy
.done
  pop af
  SET_BANK
  ret

_RenderTextWidth::;de = text (0 ends it), returns its width in the variable width font in a (4 a character
;in 512x448's columns)
  ld a, [_screen_cells]
  and a
  jr z, .vwf
  ld b, 0
.cells
  ld a, [de]
  and a
  jr z, .counted
  inc de
  ld a, b
  add 4
  ld b, a
  jr .cells
.counted
  ld a, b
  ret
.vwf
  ldh a, [loaded_bank]
  push af
  ld a, BANK(FontVWFWidths)
  SET_BANK
  ld b, 0
.loop
    ld a, [de]
    and a
    jr z, .done
    inc de
    push de
    ld e, a
    ld d, 0
    ld hl, FontVWFWidths
    add hl, de
    ld a, [hl]
    pop de
    add a, b
    ld b, a
    jr .loop
.done
  pop af
  SET_BANK
  ld a, b
  ret

_EditorRedraw::
  SGB_JUMP 6
  ld a, $FF
  ld hl, row_font
  ld bc, RENDER_BLOCKS
  jp mem_Set

_EditorDraw::
  SGB_JUMP 3
  ld a, [_render_pending]
  cp a, 2
  jr nz, .waitScroll
.waitSettled;GBC one row scroll: the new row's block is the one the last scroll left, wait until it's off screen
    ldh a, [rSCY]
    ld hl, render_target_scy
    cp a, [hl]
    jr nz, .waitSettled
  jr .draw
.waitScroll;a block that left the screen isn't drawn into until the scroll is applied
    ld a, [_render_pending]
    and a
    jr nz, .waitScroll
.draw
  ldh a, [loaded_bank]
  push af
  ld a, BANK(RenderRow)
  SET_BANK
  xor a
.loop
    ld [draw_row], a
    ld c, a
    ldh a, [render_background]
    and a
    jr z, .row
    ld a, c;a module has the BG map and the text rows' tiles (ModBackground): only the bars and a box
    and a
    jr z, .row
    cp a, TB_ROWS-1
    jr z, .row
    ld hl, _render_box_top
    sub a, [hl]
    jr c, .skip
    inc hl
    cp a, [hl];render_box_rows
    jr nc, .skip
.row
    ld b, 0
    ld hl, _render_row_fonts
    add hl, bc
    ld e, [hl]
    ld hl, _render_row_lines
    add hl, bc
    ld a, [hl]
    ld d, a
    call RenderLineStyled
    jr nc, .font
    ld a, e;the mono font (8x8 tiles) has no heading fonts
    and a
    jr z, .font
    ld a, d
    add a, a;markdown headings 1-4 have their own fonts
    add a, LOW(tb_row_states+1)
    ld l, a
    ld a, HIGH(tb_row_states+1)
    adc a, 0
    ld h, a
    ld a, [hl]
    and a, MD_HEADING
    jr z, .font
    cp a, 5
    jr nc, .font
    add a, FONT_H1-1
    ld e, a
.font
    ld a, [draw_row]
    call RenderRow
.skip
    ld a, [draw_row]
    inc a
    cp a, TB_ROWS
    jr c, .loop
  pop af
  SET_BANK
  ld hl, _render_pending
  ld a, [hl]
  cp a, 2
  ret nz
  dec [hl];drawn, the scroll starts once the rows are transferred
  ret

;returns x of character a in [_tb_found_row] of tile_buffer in a, from its styled widths
;a = tile_buffer row, returns carry if it's text scanned by TBScanRow (its widths and styles are in
;tile_attrs), not the on screen keyboard, bars, browser or help, only affects a
RenderLineStyled:
  push hl
  ld hl, _tb_rows
  cp a, [hl]
  pop hl
  ret nc
  ld a, [_render_text]
  add a, $FF
  ret

_RenderCursorX::
RenderCursorX::
  ld c, a;column
  ld a, [_tb_found_row]
  call RenderRowAddress
  LD_DE_VAR _tile_attrs
  add hl, de
  ld b, 0;x
  ld a, c
  and a
  jr z, .done
.sum
    ld a, [hli]
    and a, STYLE_WIDTH
    add a, b
    jr c, .clamp
    ld b, a
    dec c
    jr nz, .sum
.done
  ld a, b
  ld hl, _screen_width
  cp a, [hl]
  ret c
.clamp
  ld a, [_screen_width];hanging space or line feed, right edge of the screen
  dec a
  ret

;LCD interrupt: changes LCDC at render_events (tile data mode and window), and at line 144 applies
;a staged scroll and sets LCDC for the top of the next frame
RenderLCDInterrupt::
  ldh a, [rLYC]
  cp a, SCRN_Y
  jr z, .vblank
  ld a, [render_event_index]
  ld e, a
  inc a
  ld [render_event_index], a
  ld d, 0
  ld hl, render_events
  add hl, de
  add hl, de
  ld a, [hli]
  ld d, a;LY
  ld b, [hl];LCDC bits
.wait;the interrupt is on the line before, change LCDC in its HBlank (or right away if it's late)
    ldh a, [rLY]
    cp a, d
    jr nc, .change
    ldh a, [rSTAT]
    and a, STATF_LCD
    jr nz, .wait
.change
  call .setLCDC
  ld a, [render_event_index]
  ld hl, render_event_count
  cp a, [hl]
  jr nc, .nextVBlank
  ld hl, render_events
  add a, a
  add a, l
  ld l, a
  adc a, h
  sub a, l
  ld h, a
  ld a, [hl]
  dec a
  ldh [rLYC], a
  ret
.nextVBlank
  ld a, SCRN_Y
  ldh [rLYC], a
  ret

.vblank
  ld hl, _render_frames
  inc [hl]
  jr nz, .counted
  inc hl
  inc [hl]
.counted
  ld a, [_render_pending]
  cp a, 1
  jr nz, .animate
  ldh a, [rHDMA5]
  bit 7, a
  jr z, .animate;a row is still being transferred; cancelled HDMA is idle too
  ld a, [_render_pending_scy]
  ld [render_target_scy], a
  ld a, [render_pending_anim]
  and a
  jr nz, .staged
  ld a, [_render_pending_scy]
  ldh [rSCY], a
.staged
  ld a, [render_pending_wy]
  ldh [rWY], a
  ld hl, render_pending_lcdc
  ld de, render_top_lcdc
  ld b, 2+RENDER_EVENTS*2;top LCDC, count, events
.copyEvents
    ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .copyEvents
  xor a
  ld [_render_pending], a
  ld [render_pending_anim], a
.animate;GBC: SCY moves SCROLL_STEP pixels toward render_target_scy
  ld a, [render_target_scy]
  ld b, a
  ldh a, [rSCY]
  ld c, a
  ld a, b
  sub a, c
  jr z, .frameStart
  bit 7, a
  jr nz, .back
  cp a, SCROLL_STEP+1
  jr c, .arrive
  ld a, c
  add a, SCROLL_STEP
  jr .setSCY
.back
  cp a, LOW(-SCROLL_STEP)
  jr nc, .arrive
  ld a, c
  sub a, SCROLL_STEP
  jr .setSCY
.arrive
  ld a, b
.setSCY
  ldh [rSCY], a
.frameStart
  ld a, [render_top_lcdc]
  ld b, a
  call .setLCDC
  xor a
  ld [render_event_index], a
  ld a, [render_event_count]
  and a
  jr z, .nextVBlank
  ld a, [render_events]
  dec a
  ldh [rLYC], a
  ret

.setLCDC;b = LCDCF_BG8000 and LCDCF_WINON bits, and WIN_TRACK for the window at the scroll bar's track (WX)
  ld a, b
  rra
  ld a, 7
  jr nc, .wx
  ld a, SCROLL_WX
.wx
  ldh [rWX], a
  ldh a, [rLCDC]
  and a, ~(LCDCF_BG8000 | LCDCF_WINON | LCDCF_BG9C00)
  ld c, a
  ld a, b
  and a, LCDCF_BG8000 | LCDCF_WINON | LCDCF_BG9C00
  or a, c
  ldh [rLCDC], a
  ret

;stages LCDC for render_row_blocks, applied with SCY at line 144: tile data mode switches (blocks
;0-5 need $8000 mode, 9-14 $8800, the rest work in either, so switches go in the middle of them),
;and the window, which shows the rows above and below the text rows (file name bar, on screen
;keyboard, status bar). The window is turned off after the top bar and back on for the bottom rows,
;where it carries on from its next line (window map row 1). Without the top bar WY is the first
;bottom row, the window only starts where LY reaches WY while it's on. With the scroll bar (src/ui/scrollbar.asm)
;the window is on every line from the top, at the track on the text rows. RenderWindowRows lays out its rows
_RenderStage::
  call RenderWindowRows
  ld a, [scroll_shown]
  and a
  ld a, 0
  jr nz, .setWY
  ld a, [_render_text_top]
  ld hl, _grid_pin;(or a pinned row: the window from the top too)
  or a, [hl]
  ld a, 0
  jr nz, .setWY
  ld a, [_tb_rows]
  add a, a
  add a, a
  add a, a
.setWY
  ld [render_pending_wy], a
  ld hl, _render_row_blocks
  ld c, TB_ROWS
.findTopMode;of the first block that needs one
    ld a, [hli]
    call RenderBlockMode
    cp a, $FF
    jr nz, .topMode
    dec c
    jr nz, .findTopMode
  ld a, LCDCF_BG8000
.topMode
  ld [stage_mode], a
  ld a, $FF
  ld [stage_shared], a
  xor a
  ld [render_pending_count], a
  call RenderRowWindow
  ld [stage_win], a
  ld hl, stage_mode
  or a, [hl]
  ld [render_pending_lcdc], a
  ld c, 0;row
.row
    ld a, c
    call RenderRowWindow
    ld hl, stage_win
    cp a, [hl]
    jr z, .block
    ld [hl], a
    ld a, c
    add a, a
    add a, a
    add a, a
    call StageEvent
.block
    ld hl, _render_row_blocks
    ld b, 0
    add hl, bc
    ld a, [hl]
    call RenderBlockMode
    cp a, $FF
    jr nz, .needsMode
    ld a, [stage_shared]
    cp a, $FF
    jr nz, .next
    ld a, c
    ld [stage_shared], a
    jr .next
.needsMode
    ld hl, stage_mode
    cp a, [hl]
    jr z, .sameMode
    ld [hl], a
    ld a, [stage_shared]
    cp a, $FF
    ld a, c
    jr z, .switchLY;no shared rows before it, switch at the row
    ld a, [stage_shared]
    add a, c
    dec a
    srl a;middle of the shared rows
.switchLY
    add a, a
    add a, a
    add a, a
    call StageEvent
.sameMode
    ld a, $FF
    ld [stage_shared], a
.next
    inc c
    ld a, c
    cp a, TB_ROWS
    jr c, .row
  ld a, [_render_gbc]
  and a
  ld a, 1
  jr z, .setPending
  ld a, [_render_pending_scy]
  ld hl, render_target_scy
  sub a, [hl]
  cp a, 8
  jr z, .animate
  cp a, LOW(-8)
  jr z, .animate
  xor a
  ld [render_pending_anim], a
  inc a
  jr .setPending
.animate;one row: EditorDraw draws the new row into the ring's spare block, then it scrolls in
  ld a, 1
  ld [render_pending_anim], a
  inc a
.setPending
  ld [_render_pending], a
  ret

;a = block, returns LCDCF_BG8000 or 0 for the tile data mode it needs, $FF if either works, affects e
RenderBlockMode:
  ld e, a
  ld a, [_render_gbc]
  and a
  ld a, e
  jr z, .dmg
  xor a;GBC blocks are all $8800 tiles
  ret
.dmg
  cp a, 6
  jr c, .mode8000
  cp a, 9
  jr c, .either
  cp a, 15
  jr c, .mode8800
.either
  ld a, $FF
  ret
.mode8000
  ld a, LCDCF_BG8000
  ret
.mode8800
  xor a
  ret

;a = screen row, returns LCDCF_WINON if the window shows it (it isn't a text row), 0 if not (the scroll
;bar's track: LCDCF_WINON | WIN_TRACK), affects b, hl
RenderRowWindow:
  ld hl, _render_text_top
  sub a, [hl]
  jr c, .window
  ld b, a
  ld hl, _grid_pin;(ModGrid's pinned rows are the window's)
  cp a, [hl]
  jr c, .window
  ld a, [_tb_rows]
  dec a
  cp a, b
  jr c, .window
  ld a, [scroll_shown]
  and a
  ret z
  ld a, LCDCF_WINON | WIN_TRACK
  ret
.window
  ld a, LCDCF_WINON
  ret

;a = LY, stages a change to stage_mode and stage_win there, merged into the last one if it's at the same
;LY or later (a mode switch in shared rows can move down to a window change), keeps bc
StageEvent:
  ld d, a
  ld a, [stage_win]
  ld hl, stage_mode
  or a, [hl]
  ld e, a;LCDC bits
  ld a, [render_pending_count]
  and a
  jr z, .add
  dec a
  add a, a
  ld hl, render_pending_events
  add a, l
  ld l, a
  adc a, h
  sub a, l
  ld h, a
  ld a, [hli];last LY
  cp a, d
  jr c, .add
  ld [hl], e
  ret
.add
  ld a, [render_pending_count]
  cp a, RENDER_EVENTS
  ret nc
  inc a
  ld [render_pending_count], a
  dec a
  add a, a
  ld hl, render_pending_events
  add a, l
  ld l, a
  adc a, h
  sub a, l
  ld h, a
  ld [hl], d
  inc hl
  ld [hl], e
  ret

_RenderSetMapRow::;a = BG map row, e = block
  ld hl, block_map_rows
  ld d, 0
  add hl, de
  ld [hl], a
  ld hl, block_accents;the new map row's attributes have no accent palettes, draw it again
  add hl, de
  ld b, [hl]
  ld [hl], d
  inc b
  dec b
  jr z, .mapRow
  ld hl, row_font
  add hl, de
  ld [hl], $FF
.mapRow
  push af
  push de
  call RenderWaitDMA;VBK stays put while a row is transferred
  xor a
  ldh [rVBK], a;the last row may have gone to bank 1
  ld d, 0
  ld hl, BlockTileIndex
  ld a, [_render_gbc]
  and a
  jr z, .tileIndex
  ld hl, BlockTileIndexGBC
.tileIndex
  add hl, de
  ld a, [hl]
  ld hl, render_map_row
  ld b, TB_COLS
.index
    ld [hli], a
    inc a
    dec b
    jr nz, .index
  pop bc;block in c
  pop af
  ld l, a
  ld h, 0
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl;row * SCRN_VX_B
  ld de, _SCRN0
  add hl, de
  ld d, h
  ld e, l
  push de
  push bc
  ld hl, render_map_row
  ld bc, TB_COLS
  call mem_CopyVRAM
  pop bc
  pop de
  ld a, [_render_gbc]
  and a
  ret z
  ld a, c;GBC attributes: tiles from VRAM bank 1 for blocks 12 and up
  cp a, GBC_BANK1_BLOCK
  ld a, 0
  jr c, .attributes
  ld a, %00001000
.attributes
  ld hl, render_map_row
  ld b, TB_COLS
.attribute
    ld [hli], a
    dec b
    jr nz, .attribute
  ld a, 1
  ldh [rVBK], a
  ld hl, render_map_row
  ld bc, TB_COLS
  call mem_CopyVRAM
  xor a
  ldh [rVBK], a
  ret

;Wait for HDMA to become idle. A cancelled transfer retains its remaining
;count, so bit 7 can be set without the register reading $FF. DMG reads $FF.
RenderWaitDMA:
  ldh a, [rHDMA5]
  bit 7, a
  jr z, RenderWaitDMA
  ret

;display should be off, clears tiles, sets the background map, starts the LCD interrupt
RenderSetup::
  ldh a, [sys_info]
  and a, SYS_INFO_GBC
  jr z, .setGBC
  ld a, 1
.setGBC
  ld [_render_gbc], a
  ld b, a
  ldh a, [sys_info]
  and a, SYS_INFO_SGB
  or a, b
  jr z, .setHighlight
  ld a, 1
.setHighlight
  ld [render_highlight], a
  ld a, $FF
  ld hl, block_map_rows
  ld bc, RENDER_BLOCKS
  call mem_Set
  xor a
  ld hl, block_accents
  ld bc, RENDER_BLOCKS
  call mem_Set
  call SGBAttrReset
  call ScrollForget
  xor a
  ld hl, _VRAM8000
  ld bc, $1800
  call mem_SetVRAM
  ld a, [_render_gbc]
  and a
  jr z, .mapRows
  ld a, 1;VRAM bank 1: tiles and map attributes
  ldh [rVBK], a
  xor a
  ld hl, _VRAM8000
  ld bc, $2000
  call mem_SetVRAM
  xor a
  ldh [rVBK], a
.mapRows;screen row r shows block r
  xor a
.mapRow
    push af
    ld e, a
    call _RenderSetMapRow
    pop af
    inc a
    cp a, TB_ROWS
    jr c, .mapRow
  call _EditorRedraw
  HIDE_WIN
  ld a, $FF
  ld [_render_box_top], a
  xor a
  ld [_render_pending], a
  ld [render_pending_anim], a
  ld [render_target_scy], a
  ld [render_event_index], a
  ld [render_event_count], a
  ldh [rSCY], a
  ldh [rWY], a
  ld a, 7
  ldh [rWX], a
  ld a, [_render_gbc]
  and a
  ld a, LCDCF_BG8000;DMG: blocks 0-5 on top, until the editor's first Layout
  jr z, .topLCDC
  xor a
.topLCDC
  ld [render_top_lcdc], a
  ld b, a
  ldh a, [rLCDC]
  and a, ~LCDCF_BG8000
  or a, b
  or a, LCDCF_WIN9C00
  ldh [rLCDC], a
  ld a, SCRN_Y
  ldh [rLYC], a
  ld bc, RenderLCDInterrupt
  jp SetLCDInterrupt

;first tile index of each block on GBC
BlockTileIndexGBC:
FOR BLOCK, RENDER_BLOCKS
IF BLOCK < GBC_BANK1_BLOCK
  DB LOW(128 + BLOCK*TB_COLS)
ELSE
  DB LOW(128 + (BLOCK-GBC_BANK1_BLOCK)*TB_COLS)
ENDC
ENDR

;first tile index of each block, see the top of this file
BlockTileIndex:
FOR BLOCK, TB_ROWS
IF BLOCK < 6
  DB 2 + BLOCK*TB_COLS
ELIF BLOCK < 9
  DB 128 + (BLOCK-6)*TB_COLS
ELIF BLOCK < 15
  DB (BLOCK-9)*TB_COLS
ELSE
  DB 128 + (BLOCK-12)*TB_COLS
ENDC
ENDR


;C, ABI 13 (ModBackground): a = mode, d = SCY, e = SCX; returns a = the buttons held (pad and keyboard).
;Mode 1: the module draws the BG map and the tiles it shows itself, with SCX and SCY set here (call it in
;VBlank, after ModFrame) and kept: render_target_scy follows, so the LCD interrupt doesn't scroll them back.
;GBC: in $8800 mode as always, map tiles from VRAM bank 0 $8800-$8FFF and bank 1 $9000-$97FF; DMG/SGB:
;all the tiles, one tile mode ($8800). Mode 1 keeps the bars over it (mode 5: and the tool panel's 5 rows above
;the status bar, lines 96-135, from the $9C00 map's rows and the $8000 tiles 42-127, GBC: any bank), mode 2 is full screen: every call
;stages the bars' LCD events (or none). Meanwhile EditorDraw draws only the bars (the footer's clock, through
;ModFrame, included), never text rows, whose tiles are the module's; DMG/SGB: the bars move to blocks 0 and 1,
;$8000 only, on their first call (BackgroundBars). Mode 0: the text back (BackgroundText): before a box or
;menu, and before the module returns. A module writes VRAM only after mode 1 or 2 each frame: the host's rows
;go by HBlank DMA into the bank VBK has, so writes that switch VBK wait for it (RenderWaitDMA, at the top).
_ModuleAPIBackground::
  ld hl, sys_info
  bit 2, [hl]
  jp nz, _RenderOverlayStart+9;fullscreen: the SNES has the background (FsBackground), the GB's LCD is the transport
  cp a, 8
  jp nc, SGBModuleColors;8 and 9: an SGB's palettes and cells at 160x144 (src/sgb/attributes.asm)
  ld c, a;1: with the bars, 2: full screen
  and a
  jr z, .text
  call RenderWaitDMA;GBC: a row EditorDraw sent (the footer's clock) may still be going by HBlank DMA into
;whichever bank VBK has: done before the module's VRAM writes switch it (they come after this call), and
  xor a;VBK back to 0, where the host leaves the last row's bank
  ldh [rVBK], a
  ld hl, render_background
  ld a, [hl]
  and a
  jr nz, .on
  inc [hl]
  ld a, [render_target_scy]
  ldh [render_text_scy], a
  push bc
  push de
  call SGBAttrClear;SGB: the screen's rows palette 0 until the module sends its own (mode 9)
  call ScrollForget;no scroll bar: the window's rows packed, the bars' events below assume them
  call RenderWindowRows
  call MapBoxLayout;then BackgroundBars
  pop de
  pop bc
.on;the bars' LCD events, every time: a Layout may have staged the text's since
  ld a, [_render_gbc]
  and a
  ld b, LCDCF_WINON
  jr nz, .events
  ld b, LCDCF_WINON | LCDCF_BG8000;DMG/SGB: the bars' blocks are $8000 only meanwhile (BackgroundBars)
.events
  ld hl, render_events
  di
  bit 1, c;mode 2
  jr nz, .full
  ld a, 8;the header, then from line 8 no window and the module's $8800 tiles
  ld [hli], a
  xor a
  ld [hli], a
  bit 2, c;mode 5: the tool panel's 5 rows above the status bar, from the $9C00 map and the $8000 tiles
  jr z, .bar
  ld a, SCRN_Y - 8 - 5*8
  ld [hli], a
  ld a, LCDCF_BG9C00 | LCDCF_BG8000
  ld [hli], a
  inc c;(the count's 3)
.bar
  ld a, SCRN_Y - 8;the window again, carrying on at its next row: the status bar
  ld [hli], a
  ld [hl], b
  ld a, c;2, or 3 with the panel (mode 1 + 1, 5 + 1 with bit 1 off: c & 3 + 1)
  and a, 3
  inc a
  jr .count
.full
  xor a
  ld b, a
.count
  ld [render_event_count], a
  ld a, b
  ld [render_top_lcdc], a
  xor a
  ldh [rWY], a
  ei
  ld a, d
  ld [render_target_scy], a
  ldh [rSCY], a
  ld a, e
  ldh [rSCX], a
  ldh a, [button_state]
  ret
.text
  ldh a, [render_background]
  and a
  ret z
  call SGBAttrClear;SGB: the blocks' palettes, from the redraw below
  xor a
  ldh [render_background], a
  ldh [rSCX], a
  ldh a, [render_text_scy]
  ld [render_target_scy], a
  ldh [rSCY], a
  call FarCallInline;C on page 8: never jump to a page's address while a module has page 13. Inline,
;FarCallInline returns to the address under its own, so this is a tail call: nothing may be pushed
  DB BANK(_BackgroundText)
  DW _BackgroundText

BackgroundBars:;a thunk, since FarCallInline returns to the address under its own (its caller's)
  call FarCallInline
  DB BANK(_BackgroundBars)
  DW _BackgroundBars

SECTION "Render", ROMX, BANK[1]
_RenderOverlayStart::
ASSERT LOW(render_bitmap) == 0, "render_bitmap must be page aligned"

;bc = glyph, returns the glyph styled by [render_look] and [render_head] in bc (render_glyph if it
;changed, copied from its styled font)
RenderStyleGlyph:
;the styled fonts come from the data file; the mono font (8x8 tiles) has none
  ld a, [render_row_font]
  and a
  ret z
  ld a, [_data_loaded]
  and a
  ret z
  ld a, [render_head]
  and a
  jr nz, .font
  ld a, [render_look]
  and a, LOOK_BOLD | LOOK_ITALIC
  ret z
  add a, 4
  ld e, a
  ld a, [render_row_font]
  cp a, FONT_FIXED
  ld a, e
  jr z, .font
  ld a, [render_look]
  bit 7, a;LOOK_CODE: the code font in a proportional row isn't styled
  ret nz
  ld a, e
  add a, 3;VWF
.font;a = styled font + 1
  dec a
  add a, a
  add a, a
  add a, LOW(DATA_BLOCK + DATA_FONTS)
  ld e, a;the font's first block
  ld a, [render_glyphs];the glyph's offset in its font
  ld l, a
  ld a, c
  sub a, l
  ld l, a
  ld a, [render_glyphs+1]
  ld h, a
  ld a, b
  sbc a, h
  ld h, a
  srl a
  add a, e
  ld e, a;block
  ld a, h
  and a, 1
  or a, HIGH(EDX_WINDOW)
  ld h, a
  ld a, e
  jp RenderWindowGlyph

DEF FontMonoGlyphs EQU $0800
INCLUDE "img/fonts/font_vwf.asm"
;The base fixed font shares the styled fonts' PSRAM glyph path. Its virtual
;address is an offset, so RenderStyleGlyph can still select styled variants.
DEF FontFixedGlyphs EQU 0

RenderFixedGlyph:;bc = virtual byte offset: fixed $0000-$07FF, mono $0800-$0FFF
  ld h, b
  ld l, c
  ld e, LOW(DATA_BLOCK + DATA_FIXED)
  bit 3, h
  jr z, .base
  res 3, h
  ld e, LOW(DATA_BLOCK + DATA_MONO)
.base
  ld a, [_data_loaded]
  and a
  jr nz, .window
  ld bc, FontVWFGlyphs;readable fallback when EDITOR.DAT is missing
  add hl, bc
  ld b, h
  ld c, l
  ret
.window
  ld a, h
  srl a
  add a, e
  ld e, a
  ld a, h
  and a, 1
  or a, HIGH(EDX_WINDOW)
  ld h, a
  ld a, e
  jp RenderWindowGlyph

;VRAM address of the first tile of each block
BlockTileAddress:
FOR BLOCK, TB_ROWS
IF BLOCK < 6
  DW _VRAM8000 + (2 + BLOCK*TB_COLS)*16
ELIF BLOCK < 9
  DW _VRAM8000 + (128 + (BLOCK-6)*TB_COLS)*16
ELIF BLOCK < 15
  DW _VRAM8000 + (256 + (BLOCK-9)*TB_COLS)*16
ELSE
  DW _VRAM8000 + (128 + (BLOCK-12)*TB_COLS)*16
ENDC
ENDR

;Return $80 only for the last text row above the visible keyboard.
RenderKeyboardEdge:;(the panel's: the text fields' rows, then the keyboard's, src/ui/panel.c)
  ld a, [_panel_state]
  and a, PANEL_FIELDS
  ld hl, _osk_shown
  or a, [hl]
  ret z
  ld a, [render_line]
  inc a
  ld hl, _tb_rows
  cp a, [hl]
  ld a, 0
  ret nz
  ld a, $80
  ret

;Reuse only the spacebar underscore's last scanline. Keep the text's other
;seven scanlines and its styles; the keyboard window begins on the next row.
RenderKeyboardLine:
  ld a, 1
  ld d, HIGH(render_dim)
  call RenderUsePlane
  ld a, 2
  ld d, HIGH(render_accent)
  call RenderUsePlane
  ld a, $FF;last row of the monospaced underscore glyph
  ld c, a
  ld b, TB_COLS
  ld hl, render_bitmap+7
.tile
  ld [hl], c
  ld h, HIGH(render_dim)
  ld [hl], 0
  ld h, HIGH(render_accent)
  ld [hl], 0
  ld h, HIGH(render_bitmap)
  ld a, l
  add a, 8
  ld l, a
  dec b
  jr nz, .tile
  ret

;a = screen row, e = font, draws the row's characters into its block if they, the font or the
;selection changed
RenderRow:
  ld [render_row], a
  ld c, a
  ld b, 0
  ld a, e
  ld [render_row_font], a
  ld hl, _render_row_blocks
  add hl, bc
  ld a, [hl]
  ld [render_block], a
  ld hl, _render_row_lines
  add hl, bc
  ld a, [hl]
  ld [render_line], a
  call RenderLineStyled
  ld a, 0
  adc a, 0
  ld [render_styled], a
  ld b, a
  ld a, [_grid_pin];the header and footer, and ModGrid's pinned rows: the bars' look (THEME_BARS)
  ld e, a
  ld a, [render_line]
  cp a, e
  jr c, .bar
  sub a, HEADER_LINE
  cp a, STATUS_LINE - HEADER_LINE + 1
.bar
  ld a, 0
  rla
  ld [render_bar], a
  or a, b
  ld [render_looks], a
  call RenderKeyboardEdge
  ld [render_keyboard_edge], a
  ld a, [render_line]
  call RenderRowAddress
  ld de, tile_buffer
  add hl, de
  ld a, l
  ld [render_src], a
  ld a, h
  ld [render_src+1], a

.checkSelection;a change makes the font check fail
  ld a, [render_row]
  add a, a
  ld c, a
  ld b, 0
  ld hl, _render_sel
  add hl, bc
  ld a, [hli]
  ld [render_sel_first], a
  ld a, [hl]
  ld [render_sel_end], a
  ld a, [render_block]
  add a, a
  ld c, a
  ld hl, block_sel
  add hl, bc
  call RenderSpanOnRow
  jr z, .oneSpan
  ld c, a;other spans: block_sel is $FF (no row's first column), their hash
  ld a, [hl]
  inc a
  jr nz, .spans
  inc hl
  ld a, [hl]
  cp a, c
  jr z, .checkBox
  dec hl
  jr .spans
.oneSpan
  ld a, [render_sel_first]
  cp a, [hl]
  jr nz, .selectionChanged
  inc hl
  ld a, [render_sel_end]
  cp a, [hl]
  jr z, .checkBox
  dec hl
.selectionChanged
  ld a, [render_sel_first]
  ld [hli], a
  ld a, [render_sel_end]
  ld [hl], a
  jr .selectionNew
.spans
  ld [hl], $FF
  inc hl
  ld [hl], c
.selectionNew
  ld a, [render_block]
  ld c, a
  ld hl, row_font
  add hl, bc
  ld [hl], $FF

.checkBox;a change makes the font check fail
  push de
  call RenderBoxSig
  ld d, a
  ld a, [render_block]
  ld c, a
  ld b, 0
  ld hl, block_box
  add hl, bc
  ld a, d
  cp a, [hl]
  ld [hl], a
  pop de
  jr z, .checkState
  ld hl, row_font
  add hl, bc
  ld [hl], $FF

.checkState;the lexer state at the row's start, a change makes the font check fail
  push de
  ld bc, 0
  ld a, [render_styled]
  and a
  jr z, .compareState
  ld a, [render_line]
  add a, a
  add a, LOW(tb_row_states)
  ld l, a
  ld a, HIGH(tb_row_states)
  adc a, 0
  ld h, a
  ld a, [hli]
  ld c, a
  ld b, [hl]
.compareState
  ld a, [render_block]
  add a, a
  ld e, a
  ld d, 0
  ld hl, block_states
  add hl, de
  ld a, [hl]
  cp a, c
  jr nz, .stateChanged
  inc hl
  ld a, [hl]
  cp a, b
  jr z, .stateSame
  dec hl
.stateChanged
  ld a, c
  ld [hli], a
  ld [hl], b
  ld a, [render_block]
  ld e, a
  ld hl, row_font
  add hl, de
  ld [hl], $FF
.stateSame
  pop de

.checkFont
  ld a, [render_block]
  ld c, a
  ld b, 0
  ld hl, row_font
  add hl, bc
  ld a, [render_keyboard_edge]
  ld c, a;include the separator in the cache tag, so toggling OSK redraws this row
  ld a, [render_row_font]
  or a, c
  cp a, [hl]
  ld [hl], a
  jr nz, .changed
.checkChars;the characters' hash against the block's (a collision keeps a stale row: 1 in 65536)
  call RenderBlockHash
  ld a, [hl]
  ld [hl], e
  cp e
  inc hl
  ld a, [hl]
  ld [hl], d
  jr nz, .redraw
  cp d
  ret z
  jr .redraw

.changed;(by its font, selection, box or state: its characters' hash for next time)
  call RenderBlockHash
  ld [hl], e
  inc hl
  ld [hl], d
.redraw

  xor a
  ld hl, render_bitmap
  ld bc, TB_WIDTH
  call mem_Set
  xor a
  ld [render_inked], a
  dec a
  ld [render_gutter_at], a;none (RenderSelectionMask)
  ld a, [render_bar];GBC: the row's palette (paper and highlight): the bars' look's, else the text's
  and a
  ld a, [_style_looks + THEME_BARS]
  jr nz, .basePalette
  ld a, [_style_looks + STYLE_TEXT]
.basePalette
  swap a
  and a, 7
  ld [render_base_pal], a
  jr z, .palettes
  ld hl, render_inked
  ld [hl], 8;palettes set
.palettes
  ld hl, render_pals
  ld bc, TB_COLS
  call mem_Set

  ld hl, FontMonoGlyphs
  ld de, FontVWFWidths
  ld a, [render_row_font]
  and a
  jr z, .setFont
  ld hl, FontVWFGlyphs
  ld de, FontVWFWidths
  dec a
  jr z, .setFont
  ld hl, FontFixedGlyphs
  ld de, FontVWFWidths;fixed width is handled directly by RenderGlyph
  dec a
  jr z, .setFont
  ld [render_head], a;headings: the fixed font's glyphs, their own fonts are styled fonts
  jr .setGlyphs
.setFont
  xor a
  ld [render_head], a
.setGlyphs
  ld a, l
  ld [render_glyphs], a
  ld a, h
  ld [render_glyphs+1], a
  ld a, e
  ld [render_widths], a
  ld a, d
  ld [render_widths+1], a
  call RenderSelectionMask

  ld a, [render_row_font]
  and a
  jr nz, .textInset
  ld a, [render_styled]
  and a
  jr nz, .monoLeft
  ld a, [_osk_shown]
  and a
  jr z, .startX
  ld a, OSK_INSET
  jr .startX
.monoLeft
  xor a
  jr .startX
.textInset
  ld a, 1;glyphs end with their gap, so the cursor (at x) sits in the gap before a character
.startX
  ld [render_x], a
  call RenderRowBlank
  jp z, .toVRAM;nothing to draw: the bitmap stays paper (a cleared screen's rows: a frame's glyphs each on DMG)
  ld b, TB_STRIDE
.char
    ld a, [render_x]
    cp a, TB_WIDTH
    jr nc, .toVRAM
    LD_HL_VAR render_src
    ld a, [hli]
    ld c, a
    ST_HL_VAR render_src
    ld a, [render_styled];a row's markers (not a text row's, whose chars are the document's)
    and a
    jr nz, .ordinaryChar
    ld a, c
    cp a, FOOTER_MARKER;private footer marker: right-align the cached clock in pixels
    jr z, .footer
    cp a, FIELD_DIM;the rest in dim ink (a text field's hint)
    jr z, .dim
    cp a, FIELD_RIGHT;the rest at the right edge (a text field's close button), in the row's ink after a hint's dim
    jr nz, .ordinaryChar
    ld a, [render_bar]
    ld [render_looks], a
    ld a, [_screen_width]
    sub a, FIELD_RIGHT_WIDTH
    jr .markerX
.dim
    ld a, 2
    ld [render_looks], a
    jr .nextChar
.footer
    ld a, [_footer_x]
.markerX
    ld [render_x], a
    jr .nextChar
.ordinaryChar
    ld de, tile_attrs - tile_buffer - 1
    add hl, de
    ld a, [hl]
    ld [render_attr], a
    swap a
    and a, $0F
    ld l, a
    ld a, [render_bar]
    and a
    jr z, .styleLook
    ld l, THEME_BARS
  .styleLook
    ld a, l
    add a, LOW(_style_looks)
    ld l, a
    ld a, HIGH(_style_looks)
    adc a, 0
    ld h, a
    ld a, [render_looks]
    cp a, 2;after FIELD_DIM
    ld a, [hl]
    jr nz, .look
    ld a, LOOK_DIM
  .look
    ld [render_look], a
    ld a, c
    push bc
    call RenderGlyph
    pop bc
.nextChar
    dec b
    jr nz, .char

.toVRAM
  ld a, [render_keyboard_edge]
  and a
  call nz, RenderKeyboardLine
  call RenderBox
  call RenderWaitDMA;GBC: the last row's transfer reads render_dma_buffer
  call RenderEncode
  ld a, [_render_gbc]
  and a
  jp nz, RenderRowDMA
  ld a, [render_highlight];SGB
  and a
  call nz, SGBRecordRow
  ld a, [render_block]
  add a, a
  ld c, a
  ld b, 0
  ld hl, BlockTileAddress
  add hl, bc
  ld a, [hli]
  ld e, a
  ld d, [hl]
RenderCopyTiles:;DE = destination in the selected VRAM bank; DMG or CGB without HDMA
  ld hl, render_dma_buffer
  ld c, TB_WIDTH;two bytes per iteration, all rows are a whole number of tiles
.next
  ; The STAT check and stores must be atomic. An LCD interrupt after a poll
  ; could otherwise return in mode 3 and the PPU would discard the writes.
  ; Keep the critical section short so raster interrupts still meet deadlines.
  di
  ldh a, [rSTAT]
  and a, STATF_BUSY
  jr nz, .busy
.write
REPT 2;fits in mode 2 even if the poll caught the end of HBlank/VBlank
  ld a, [hli]
  ld [de], a
  inc de
ENDR
  ei
  dec c
  jr nz, .next
  ret
.busy
  ei
  jr .next

;GBC: wide modules use CPU copies; otherwise HBlank DMA runs
;while the CPU carries on (VBK stays on the block's bank until it's done, see RenderWaitDMA)
RenderRowDMA:
  call RenderWritePalettes
RenderRowUpload:;GBC: render_dma_buffer to render_block, attributes already written
  ld a, [render_block]
  ld e, a
  cp a, GBC_BANK1_BLOCK
  ld a, 0
  jr c, .bank
  inc a
.bank
  ldh [rVBK], a
  ld d, 0
  ld hl, BlockTileAddressGBC
  add hl, de
  add hl, de
  ld a, [hli]
  ld e, a
  ld d, [hl]
  ld a, [_render_cpu_copy]
  and a
  jp nz, RenderCopyTiles
  ld a, [_module_busy]
  and a
  jr z, .dma
  ld a, [_module_wide]
  and a
  jp nz, RenderCopyTiles
.dma
  ld a, HIGH(render_dma_buffer)
  ldh [rHDMA1], a
  ld a, LOW(render_dma_buffer)
  ldh [rHDMA2], a
  ld a, d
  ldh [rHDMA3], a
  ld a, e
  ldh [rHDMA4], a
  ld a, $80 | (TB_WIDTH*2/16-1);HBlank DMA, 16 bytes per HBlank
  ldh [rHDMA5], a
  ret

;C: a = screen row, de = 20 tiles of 2bpp (TB_WIDTH*2 bytes): sends them to the row's block as they are,
;over what EditorDraw drew there (call it first). The row's cache still says that, so EditorDraw leaves
;them until the row's text, font, selection or a box over it changes; EditorRedraw puts the text back.
;GBC: the row's cells use BG palette 7, four greys. DMG/SGB: dark mode inverts BGP (and SGB's colours),
;so the tiles are inverted to keep their shades.
DEF RAW_PALETTE EQU 7;GBC BG palette of raw rows (the theme sets 0-4)
_RenderRawRow::
  push de
  ld c, a
  ld b, 0
  ld hl, _render_row_blocks
  add hl, bc
  ld a, [hl]
  ld [render_block], a
  call RenderWaitDMA;the last row's transfer reads render_dma_buffer
  pop hl
  ld de, render_dma_buffer
  ld bc, TB_WIDTH*2
  call mem_Copy
  ld a, [_render_gbc]
  and a
  jr nz, .gbc
  ld a, [_theme]
  and a
  jr z, .dmgCopy
  ld hl, render_dma_buffer
  ld c, TB_WIDTH*2/2
.invert
    ld a, [hl]
    cpl
    ld [hli], a
    ld a, [hl]
    cpl
    ld [hli], a
    dec c
    jr nz, .invert
.dmgCopy
  ld a, [render_block]
  add a, a
  ld c, a
  ld b, 0
  ld hl, BlockTileAddress
  add hl, bc
  ld a, [hli]
  ld e, a
  ld d, [hl]
  jp RenderCopyTiles
.gbc
  ld a, [_raw_palettes+1]
  and a
  jr nz, .themed;the theme's palettes, given a tile each
  ld a, BCPSF_AUTOINC | (RAW_PALETTE * 8)
  ldh [rBCPS], a
  ld hl, RawPalette
  ld c, 8
.palette
    LCD_WAIT_VRAM
    ld a, [hli]
    ldh [rBCPD], a
    dec c
    jr nz, .palette
.themed
  ld a, [render_block]
  ld c, a
  ld b, 0
  ld hl, block_accents
  add hl, bc
  ld [hl], 2;not palette 0: the row's next normal draw writes its attributes again
  ld hl, block_map_rows
  add hl, bc
  ld a, [hl]
  cp a, $FF
  jp z, RenderRowUpload
  push af
  ld a, c
  cp a, GBC_BANK1_BLOCK
  ld a, RAW_PALETTE
  jr c, .bank
  or a, %00001000
.bank
  ld hl, render_map_row
  ld b, TB_COLS
.attribute
    ld [hli], a
    dec b
    jr nz, .attribute
  ld a, [_raw_palettes+1]
  and a
  jr z, .attributes
  ld d, a
  ld a, [_raw_palettes]
  ld e, a
  ld hl, render_map_row
  ld b, TB_COLS
.themedAttribute
    ld a, [hl]
    and a, %00001000;the VRAM bank
    ld c, a
    ld a, [de]
    and a, 7
    or a, c
    ld [hli], a
    inc de
    dec b
    jr nz, .themedAttribute
.attributes
  pop af
  ld l, a
  ld h, 0
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl;row * SCRN_VX_B
  ld de, _SCRN0
  add hl, de
  ld d, h
  ld e, l
  ld a, 1
  ldh [rVBK], a
  ld hl, render_map_row
  ld bc, TB_COLS
  call mem_CopyVRAM
  xor a
  ldh [rVBK], a
  jp RenderRowUpload

RawPalette:
  RGB 31, 31, 31
  RGB 21, 21, 21
  RGB 10, 10, 10
  RGB 0, 0, 0

;VRAM address of the first tile of each block on GBC (blocks 12 and up are in bank 1)
BlockTileAddressGBC:
FOR BLOCK, RENDER_BLOCKS
IF BLOCK < GBC_BANK1_BLOCK
  DW _VRAM8000 + (128 + BLOCK*TB_COLS)*16
ELSE
  DW _VRAM8000 + (128 + (BLOCK-GBC_BANK1_BLOCK)*TB_COLS)*16
ENDC
ENDR

;sets render_mask to the pixels from column [render_sel_first] to [render_sel_end], and those of the row's
;other spans (render_spans: multiple selections, src/editor/carets.asm)
RenderSelectionMask:
  ld hl, render_mask
  call RenderSpanMask
  ld de, _render_spans
  ld b, RENDER_SPANS
.each
  ld a, [render_row]
  ld h, d
  ld l, e
  cp a, [hl]
  jr nz, .next
  inc hl
  ld a, [hli]
  ld [render_sel_first], a
  ld a, [hl]
  ld [render_sel_end], a
  push de
  push bc
  ld hl, render_box_mask;(RenderBox makes its own again)
  call RenderSpanMask
  ld hl, render_mask
  ld de, render_box_mask
  ld c, TB_COLS
.or
  ld a, [de]
  inc de
  or a, [hl]
  ld [hli], a
  dec c
  jr nz, .or
  pop bc
  pop de
.next
  inc de
  inc de
  inc de
  dec b
  jr nz, .each
  ld a, [_grid_gutter];ModGrid's: a text row's last tiles drawn like the bars (src/ui/panel.c)
  and a
  ret z
  ld b, a
  ld a, [_render_text_top]
  ld c, a
  ld a, [render_row]
  sub a, c
  ret c
  ld hl, _grid_pin
  cp a, [hl]
  ret c;(a pinned row is selected whole)
  ld c, a
  ld a, [_tb_rows]
  dec a
  cp a, c
  ret c
  ld a, LOW(render_mask) + TB_COLS;its tiles in the bars' palette too (RenderWritePalettes, SGBRecordRow)
  sub a, b
  ld [render_gutter_at], a
  ld hl, render_inked
  set 3, [hl];(palettes set)
  ld hl, render_mask + TB_COLS
.gutter
  dec hl
  ld [hl], $FF
  dec b
  jr nz, .gutter
  ret

;nz if render_spans has one on [render_row], a then a hash of the row's spans and render_sel_first, end (bc,
;de, hl kept)
RenderSpanOnRow:
  push hl
  push de
  push bc
  ld a, [render_sel_first]
  rlca
  ld hl, render_sel_end
  xor a, [hl]
  ld e, a;the hash
  ld c, 0;spans on the row
  ld hl, _render_spans
  ld b, RENDER_SPANS
.each
  ld a, [render_row]
  cp a, [hl]
  inc hl
  jr nz, .skip
  inc c
  ld a, e
  rlca
  xor a, [hl]
  rlca
  inc hl
  xor a, [hl]
  dec hl
  ld e, a
.skip
  inc hl
  inc hl
  dec b
  jr nz, .each
  ld a, c
  and a, a
  ld a, e
  pop bc
  pop de
  pop hl
  ret

;hl = 20 bytes: the pixels from column [render_sel_first] to [render_sel_end]
RenderSpanMask:
  push hl
  ld a, [render_sel_first]
  ld hl, render_sel_end
  cp a, [hl]
  jr nz, .selected
  pop hl
  xor a
  ld bc, TB_COLS
  jp mem_Set
.selected
  call RenderColumnX
  ld [render_sel_x], a
  ld a, [render_sel_end]
  cp a, $FF
  ld a, TB_WIDTH
  jr z, .setEnd
  ld a, [render_sel_end]
  call RenderColumnX
.setEnd
  ld [render_sel_end_x], a
  pop hl
  ;fall through

;hl = 20 bytes, sets the bits of each tile from [render_sel_x] to [render_sel_end_x]
RenderMask:
  ld c, 0;tile's x
.tile
    ld a, [render_sel_x]
    call .clampToTile
    ld e, a;selected pixels start
    ld a, [render_sel_end_x]
    call .clampToTile;and end
    push hl
    ld hl, RenderMaskBits
    ld d, 0
    add hl, de
    ld d, [hl]
    ld hl, RenderMaskBits
    add a, l
    ld l, a
    adc a, h
    sub a, l
    ld h, a
    ld a, [hl]
    xor a, d
    pop hl
    ld [hli], a
    ld a, c
    add a, 8
    ld c, a
    cp a, TB_WIDTH
    jr c, .tile
  ret
.clampToTile;a = x, returns a - c clamped to 0-8
  sub a, c
  jr nc, .notBefore
  xor a
  ret
.notBefore
  cp a, 8
  ret c
  ld a, 8
  ret

;$FF >> n, so pixels n to m of a tile are RenderMaskBits[n] ^ RenderMaskBits[m]
RenderMaskBits: DB $FF, $7F, $3F, $1F, $0F, $07, $03, $01, $00

;a = column, returns its x in the row at [render_src] (styled widths in text rows), at most TB_WIDTH
RenderColumnX:
  and a
  ret z
  ld c, a
  ld b, 0;x
  LD_HL_VAR render_src
  ld a, [render_styled]
  and a
  jr z, .sum
  ld de, tile_attrs - tile_buffer
  add hl, de
.sumStyled
    ld a, [hli]
    and a, STYLE_WIDTH
    add a, b
    jr c, .clamp
    ld b, a
    dec c
    jr nz, .sumStyled
  jr .done
.sum
    ld a, [hli]
    cp a, FIELD_RIGHT;the rest at the right edge, as the row draws it (a text field's close button)
    jr z, .right
    push hl
    ld e, a
    ld d, 0
    LD_HL_VAR render_widths
    add hl, de
    ld a, [hl]
    pop hl
    add a, b
    jr c, .clamp
.sumNext
    ld b, a
    dec c
    jr nz, .sum
  jr .done
.right
    ld a, [_screen_width]
    sub a, FIELD_RIGHT_WIDTH + 1;(the row's glyphs start 1 pixel in)
    jr .sumNext
.done
  ld a, b
  cp a, TB_WIDTH
  ret c
.clamp
  ld a, TB_WIDTH
  ret

;returns the box line on [render_row] + 1 in a, $80 set if it's selected and the box's generation
;in bits 4-6, 0 if the box doesn't cover the row
RenderBoxSig:
  ld a, [_render_box_top]
  ld b, a
  ld a, [render_row]
  sub a, b
  jr c, .none
  ld hl, _render_box_rows
  cp a, [hl]
  jr nc, .none
  ld b, a
  ld a, [_render_box_sel]
  cp a, b
  ld a, b
  jr nz, .notSelected
  or a, $80
.notSelected
  inc a
  ld b, a
  ld a, [_render_box_gen]
  and a, 7
  swap a
  or a, b
  ret
.none
  xor a
  ret

;draws the box over render_bitmap if it covers [render_row]: clears the box, draws the text
;and the border, highlights the selected row (the text's selection stays outside the box)
RenderBox:
  call RenderBoxSig
  and a
  ret z
  ld b, a
  and a, $0F
  dec a
  ld [render_box_line], a
  xor a
  bit 7, b
  push af;z = not selected

  ld bc, $0008;all 8 lines
  ld a, [render_box_line]
  and a
  jr nz, .notFirst
  ld bc, $0404;lower half
.notFirst
  inc a
  ld hl, _render_box_rows
  cp a, [hl]
  jr nz, .setLines
  ld bc, $0004;upper half
.setLines
  ld a, b
  ld [render_box_y], a
  ld a, c
  ld [render_box_h], a

  ld a, [_render_box_x]
  ld [render_sel_x], a
  ld b, a
  ld a, [_render_box_w]
  add a, b
  ld [render_sel_end_x], a
  ld hl, render_box_mask
  call RenderMask
  ld hl, render_mask;the selection isn't drawn in the box
  ld de, render_box_mask
  ld c, TB_COLS
.unselect
    ld a, [de]
    inc de
    cpl
    and a, [hl]
    ld [hli], a
    dec c
    jr nz, .unselect
  ld h, HIGH(render_bitmap)
  call .clear
  ld a, [render_inked]
  bit 0, a
  ld h, HIGH(render_dim)
  call nz, .clear
  ld a, [render_inked]
  bit 1, a
  ld h, HIGH(render_accent)
  call nz, .clear
  jr .cleared
.clear;h = plane's page, clears the box's pixels
  ld a, [render_box_y]
  ld l, a
  ld de, render_box_mask
  ld c, TB_COLS
.clearTile
    ld a, [de]
    inc de
    cpl
    push de
    push hl
    ld d, a
    ld a, [render_box_h]
    ld b, a
  .clearLine
      ld a, [hl]
      and a, d
      ld [hli], a
      dec b
      jr nz, .clearLine
    pop hl
    ld a, l
    add a, 8
    ld l, a
    pop de
    dec c
    jr nz, .clearTile
  ret
.cleared
  ld a, [render_box_h]
  cp a, 8
  jr nz, .border;half rows don't have text

.text
  ld a, [render_box_line]
  dec a;text line
  add a, a
  add a, a
  ld c, a;*4
  add a, a
  add a, a
  add a, c;*20
  ld e, a
  ld d, 0
  LD_HL_VAR _render_box_text
  add hl, de
  ST_HL_VAR render_src
  ld hl, FontVWFGlyphs
  ST_HL_VAR render_glyphs
  ld hl, FontVWFWidths
  ST_HL_VAR render_widths
  xor a
  ld [render_styled], a
  ld [render_looks], a
  ld [render_head], a
  ld a, [render_row_font]
  push af;save current row font
  ld a, DATA_FONTS;force VWF for the menu
  ld [render_row_font], a
  ld a, [_render_box_x]
  add a, 4
  ld [render_x], a
  ld a, BOX_STRIDE
  ld [render_box_count], a
.char
    LD_HL_VAR render_src
    ld a, [hli]
    and a
    jr z, .endText
    ld c, a
    ST_HL_VAR render_src
    ld a, c
    call RenderGlyph
    ld hl, render_box_count
    dec [hl]
    jr nz, .char
.endText
  pop af;restore row font
  ld [render_row_font], a
.border;sides, the top on the first line, the bottom on the last
  ld a, [_render_box_x]
  call .column
  ld a, [_render_box_x]
  ld b, a
  ld a, [_render_box_w]
  add a, b
  dec a
  call .column
  ld a, [render_box_line]
  and a
  ld e, 4
  call z, .across
  ld a, [render_box_line]
  inc a
  ld hl, _render_box_rows
  cp a, [hl]
  ld e, 3
  call z, .across

  pop af
  ret z
  ld a, [_render_box_x]
  inc a
  ld [render_sel_x], a
  ld b, a
  ld a, [_render_box_w]
  add a, b
  sub a, 2
  ld [render_sel_end_x], a
  ld hl, render_box_mask;done with it
  call RenderMask
  ld hl, render_mask
  ld de, render_box_mask
  ld c, TB_COLS
.select
    ld a, [de]
    inc de
    or a, [hl]
    ld [hli], a
    dec c
    jr nz, .select
  ret

.column;a = x, sets that pixel on the lines the box covers
  ld b, a
  and a, %11111000
  ld hl, render_box_y
  add a, [hl]
  ld l, a
  ld h, HIGH(render_bitmap)
  ld a, b
  and a, 7
  add a, LOW(RenderMaskBits)
  ld e, a
  adc a, HIGH(RenderMaskBits)
  sub a, e
  ld d, a
  ld a, [de]
  inc de
  ld b, a
  ld a, [de]
  xor a, b;just the pixel
  ld b, a
  ld a, [render_box_h]
  ld c, a
.columnLine
    ld a, [hl]
    or a, b
    ld [hli], a
    dec c
    jr nz, .columnLine
  ret

.across;e = line, sets the box's pixels on it
  ld hl, render_bitmap
  ld d, 0
  add hl, de
  ld de, render_box_mask
  ld c, TB_COLS
.acrossTile
    ld a, [de]
    inc de
    or a, [hl]
    ld [hl], a
    ld a, l
    add a, 8
    ld l, a
    dec c
    jr nz, .acrossTile
  ret

;a = character, ORs its glyph into render_bitmap at [render_x] and advances it, in text rows
;[render_attr] is its style and width
RenderGlyph:
  ld c, a
  ld b, 0
  ld a, [render_styled]
  and a
  jr z, .fontWidth
  ld a, [render_attr]
  and a, STYLE_WIDTH
  jr .setWidth
.fontWidth
  ld a, [render_row_font]
  and a
  ld a, 8
  jr z, .setWidth
  ld a, [render_row_font]
  cp a, FONT_FIXED
  ld a, 4
  jr nc, .setWidth
  LD_HL_VAR render_widths
  add hl, bc
  ld a, [hl]
.setWidth
  ld [render_w], a
  ld a, [render_styled]
  and a
  jr nz, .oneBit
  ld a, c
  dec a
  cp a, 4
  jr c, .icon;A, B, SELECT, START (1-4)
  sub a, 16
  cp a, 7
  jr nc, .oneBit
  add a, 4;the directions (17-23)
.icon
  call RenderIcon
  jp .advance
.oneBit
  ld l, c
  ld h, b
  add hl, hl
  add hl, hl
  add hl, hl
  ld a, [render_styled]
  and a
  jr z, .rowFont
  ld a, [render_head]
  and a
  jr nz, .rowFont
  ld a, [render_row_font];(in the mono font too)
  and a
  jr z, .rowFont
  ld a, [render_look]
  bit 7, a;LOOK_CODE
  jr z, .rowFont
  ld bc, FontFixedGlyphs;the code font
  jr .glyph
.rowFont
  ld a, [render_glyphs]
  ld c, a
  ld a, [render_glyphs+1]
  ld b, a
.glyph
  add hl, bc
  ld b, h
  ld c, l;glyph
  ld a, [render_looks]
  and a
  call nz, RenderStyleGlyph
  ld a, b
  cp a, 16
  call c, RenderFixedGlyph
  push bc
  ld d, HIGH(render_bitmap)
  call RenderGlyphPlane
  pop bc
  ld a, [render_looks]
  and a
  jr z, .advance
  ld a, [render_look]
  bit 2, a;LOOK_DIM
  jr z, .accent
  ld a, 1
  ld d, HIGH(render_dim)
  call RenderUsePlane
  call RenderGlyphPlane
  jr .palette
.accent
  bit 3, a;LOOK_ACCENT
  jr z, .palette
  call RenderAccentPlane
  jr z, .palette;the ink on DMG, and on SGB in a palette it doesn't have
  ld a, 2
  ld d, HIGH(render_accent)
  call RenderUsePlane
  call RenderGlyphPlane
.palette;GBC and SGB: the tiles it's in use its look's palette
  ld a, [render_highlight]
  and a
  jr z, .advance
  ld a, [render_look]
  and a, LOOK_PALETTE
  call nz, RenderSetPalettes
.advance
  ld a, [render_x]
  ld b, a
  ld a, [render_w]
  add a, b
  ld [render_x], a
  ret

;bc = glyph, d = plane's page, ORs the glyph into the plane at [render_x], affects a, bc, e, hl
RenderGlyphPlane:
  ld a, [render_x]
  and a, %11111000;tile * 8, planes start a page
  ld e, a
  ld a, [render_x]
  and a, %00000111
  jp z, .aligned
  ld a, [_data_loaded]
  and a
  jp z, .fallback
  push bc
  ld a, [EDX_BLOCK]
  ld l, a
  ld a, [EDX_BLOCK+1]
  ld h, a
  ld a, [render_x]
  and a, 7
  add a, LOW(DATA_BLOCK + DATA_SHIFTS)-1
  ld b, a
  ld a, HIGH(DATA_BLOCK + DATA_SHIFTS)
  ld [EDX_BLOCK+1], a;high byte first, then low, like the stock OS: the low byte write is what switches the window
  ld a, b
  ld [EDX_BLOCK], a
  pop bc
  push hl
  ld h, HIGH(EDX_WINDOW);paired right/left tables in the same 512-byte block
  call .shifted
  pop hl
  ld a, h
  ld [EDX_BLOCK+1], a
  ld a, l
  ld [EDX_BLOCK], a
  ret
.shifted
  ld a, [render_x]
  cp a, TB_WIDTH-8
  jp nc, .lastTile
.span;glyph line spans this tile and the next
  ld a, [bc]
  inc bc
  ld l, a
  ld a, [de]
  or a, [hl]
  ld [de], a
  inc h
  ld a, e
  add a, 8
  ld e, a
  ld a, [de]
  or a, [hl]
  ld [de], a
  dec h
  ld a, e
  sub a, 7
  ld e, a
  and a, 7
  jr nz, .span
  ret
.lastTile
  ld a, [bc]
  inc bc
  ld l, a
  ld a, [de]
  or a, [hl]
  ld [de], a
  inc e
  ld a, e
  and a, 7
  jr nz, .lastTile
  ret
.fallback;startup and in-game text work without EDITOR.DAT
  ld a, [bc]
  inc bc
  ld h, a
  ld l, 0
  ld a, [render_x]
  and a, 7
.shift
  srl h
  rr l
  dec a
  jr nz, .shift
  ld a, [de]
  or a, h
  ld [de], a
  ld a, e
  add a, 8
  cp a, TB_WIDTH
  jr nc, .nextLine
  ld e, a
  ld a, [de]
  or a, l
  ld [de], a
  ld a, e
  sub a, 8
  ld e, a
.nextLine
  inc e
  ld a, e
  and a, 7
  jr nz, .fallback
  ret

.aligned
  ld h, d
  ld l, e
.copy
  ld a, [bc]
  inc bc
  or a, [hl]
  ld [hli], a
  ld a, l
  and a, 7
  jr nz, .copy
  ret

;a = render_inked bit, d = the plane's page, clears the plane the first time a row uses it,
;preserves bc, d
RenderUsePlane:
  ld hl, render_inked
  ld e, a
  and a, [hl]
  ret nz
  ld a, e
  or a, [hl]
  ld [hl], a
  ld h, d
  ld l, 0
  xor a
  ld e, TB_WIDTH
.clear
    ld [hli], a
    dec e
    jr nz, .clear
  ret

;GBC: tiles the char at [render_x] covers use its look's palette
RenderSetPalettes:
  ld hl, render_inked
  set 3, [hl];palettes set
  ld a, [render_w]
  and a
  ret z
  ld b, a
  ld a, [render_x]
  ld c, a
  add a, b
  dec a
  cp a, TB_WIDTH
  jr c, .lastTile
  ld a, TB_WIDTH-1
.lastTile
  rrca
  rrca
  rrca
  and a, %00011111
  ld e, a
  ld a, c
  rrca
  rrca
  rrca
  and a, %00011111
  ld d, a
  add a, LOW(render_pals)
  ld l, a
  ld h, HIGH(render_pals)
  ld a, [render_look]
  swap a
  and a, %00000111
  ld b, a
.set
    ld [hl], b
    ld a, d
    cp a, e
    ret nc
    inc d
    inc l
    jr .set

;makes the row's 2bpp tiles in render_dma_buffer from render_bitmap (ink), render_dim, render_accent
;and render_mask (selected pixels), see the top of this file
RenderEncode:
  ld a, [render_inked]
  and a
  jr z, .plain
  ld a, 1;the general case reads both planes
  ld d, HIGH(render_dim)
  call RenderUsePlane
  ld a, 2
  ld d, HIGH(render_accent)
  call RenderUsePlane
  ld de, render_dma_buffer
  ld l, 0
.tile
    call .mask
    and a
    jr z, .clear
    ld a, [render_highlight]
    and a
    jr nz, .selected
  .inverted;DMG: invert both bitplanes, including raw icon shading
      ld h, HIGH(render_bitmap)
      ld a, [hl]
      ld c, a
      inc h
      ld a, [hl]
      cpl
      and a, c
      xor a, b
      ld [de], a
      inc de
      ld h, HIGH(render_accent)
      ld a, [hl]
      cpl
      and a, c
      xor a, b
      ld [de], a
      inc de
      inc l
      ld a, l
      and a, 7
      jr nz, .inverted
    jr .next
  .selected;highlight paper; raw icons keep their high plane, styled accents use ink
      ld h, HIGH(render_bitmap)
      ld a, [hl]
      ld c, a
      inc h
      ld a, [hl]
      cpl
      and a, c
      ld h, a
      ld a, c
      cpl
      and a, b
      or a, h
      ld [de], a
      inc de
      ld a, [render_inked]
      bit 2, a
      ld a, c
      jr z, .selectedHigh
      ld h, HIGH(render_accent)
      ld a, [hl]
      cpl
      and a, c
.selectedHigh
      ld [de], a
      inc de
      inc l
      ld a, l
      and a, 7
      jr nz, .selected
    jr .next
  .clear;bitplane 0 = ink & ~dim, bitplane 1 = ink & ~accent
      ld h, HIGH(render_bitmap)
      ld a, [hl]
      ld c, a
      inc h
      ld a, [hl]
      cpl
      and a, c
      ld [de], a
      inc de
      ld h, HIGH(render_accent)
      ld a, [hl]
      cpl
      and a, c
      ld [de], a
      inc de
      inc l
      ld a, l
      and a, 7
      jr nz, .clear
  .next
    ld a, l
    cp a, TB_WIDTH
    jr c, .tile
  ret

.plain;only ink, both bitplanes start as the ink
  ld de, render_dma_buffer
  ld l, 0
.plainTile
    call .mask
    ld h, HIGH(render_bitmap)
    and a
    jr z, .plainClear
    ld a, [render_highlight]
    and a
    jr nz, .plainSelected
  .plainInverted
      ld a, [hli]
      xor a, b
      ld [de], a
      inc de
      ld [de], a
      inc de
      ld a, l
      and a, 7
      jr nz, .plainInverted
    jr .plainNext
  .plainSelected
      ld a, [hli]
      ld c, a
      or a, b
      ld [de], a
      inc de
      ld a, c
      ld [de], a
      inc de
      ld a, l
      and a, 7
      jr nz, .plainSelected
    jr .plainNext
  .plainClear
      ld a, [hli]
      ld [de], a
      inc de
      ld [de], a
      inc de
      ld a, l
      and a, 7
      jr nz, .plainClear
  .plainNext
    ld a, l
    cp a, TB_WIDTH
    jr c, .plainTile
  ret

.mask;l = byte in render_bitmap, returns the tile's mask in a and b, affects h
  ld a, l
  rrca
  rrca
  rrca
  and a, %00011111
  add a, LOW(render_mask)
  push hl
  ld l, a
  ld h, HIGH(render_mask)
  ld a, [hl]
  pop hl
  ld b, a
  ret

;z if render_src's row is blank: TB_STRIDE spaces or 0s with no styles (attributes 0), whose glyphs would draw
;nothing, affects a, bc, hl
RenderRowBlank:
  LD_HL_VAR render_src
  ld b, TB_STRIDE
.char
    ld a, [hli]
    cp a, ' '
    jr z, .next
    and a
    ret nz
.next
    dec b
    jr nz, .char
  LD_HL_VAR render_src
  ld bc, tile_attrs - tile_buffer
  add hl, bc
  ld b, TB_STRIDE
.attr
    ld a, [hli]
    and a
    ret nz
    dec b
    jr nz, .attr
  ret

;nz if a look's accent ink has a plane of its own (color 1): on GBC, and on SGB if its palette is one of the
;SGB's (sgb_pal_map; the text's own accents are ink there, as on DMG), affects a, hl
RenderAccentPlane:
  ld a, [_render_gbc]
  and a
  ret nz
  ld a, [render_highlight]
  and a
  ret z
  ld a, [render_look]
  swap a
  and a, 7
  add a, LOW(sgb_pal_map)
  ld l, a
  ld h, HIGH(sgb_pal_map)
  ld a, [hl]
  and a
  ret

;SGB: the SGB palette (sgb_pal_map) of each of the row's tiles, as GBC's RenderWritePalettes has them (its
;look's, the row's when it has selected pixels), into its block's 2-bit cells (src/sgb/attributes.asm sends them)
SGBRecordRow:
  ldh a, [render_background]
  and a
  ret nz;a module has the BG map: its cells are the screen's rows meanwhile
  ld a, [render_block]
  cp a, TB_ROWS
  ret nc
  ld c, a
  add a, a
  add a, a
  add a, c
  add a, LOW(sgb_attr_rows)
  ld e, a
  adc a, HIGH(sgb_attr_rows)
  sub a, e
  ld d, a
  ld hl, render_mask
  ld b, TB_COLS
.cell
    ld a, [hl]
    and a
    jr z, .unselected
    ld a, [render_gutter_at];selected: the row's palette, a gutter tile's the bars'
    cp a, l
    ld a, [render_base_pal]
    jr c, .gutter
    jr nz, .map
  .gutter
    ld a, [_style_looks + THEME_BARS]
    swap a
    and a, 7
    jr .map
  .unselected
    push hl
    ld a, l
    add a, render_pals - render_mask
    ld l, a
    ld a, [hl]
    pop hl
  .map
    push hl
    add a, LOW(sgb_pal_map)
    ld l, a
    ld h, HIGH(sgb_pal_map)
    ld a, [hl]
    pop hl
    sla c
    sla c
    or a, c
    ld c, a
    inc l
    ld a, b
    dec a
    and a, 3
    jr nz, .next;4 cells a byte, the first in bits 7-6
    ld a, c
    ld [de], a
    inc de
  .next
    dec b
    jr nz, .cell
  ret

;GBC: writes the palette of each of the row's tiles (its accent's, 0 if it has selected pixels) to
;its map row's attributes, if it or the block's last row used accents
RenderWritePalettes:
  ldh a, [render_background]
  and a
  ret nz;a module has the BG map (ModBackground): no palettes into its rows
  ld a, [render_block]
  ld c, a
  ld b, 0
  ld hl, block_accents
  add hl, bc
  ld a, [render_inked]
  and a, 2 | 8;accent ink or palettes
  ld d, a
  or a, [hl]
  ld [hl], d
  ret z
  ld hl, block_map_rows
  add hl, bc
  ld a, [hl]
  cp a, $FF
  ret z
  push af
  ld a, c
  cp a, GBC_BANK1_BLOCK
  ld e, 0
  jr c, .bank
  ld e, %00001000
.bank
  ld bc, render_mask
  ld hl, render_map_row
  ld d, TB_COLS
.attribute
    ld a, [bc]
    and a
    jr z, .unselected
    push hl
    ld hl, render_gutter_at
    ld a, c
    sub a, [hl]
    pop hl
    ld a, [render_base_pal];selected: the row's palette, its color 1 the highlight
    jr c, .basePal
    ld a, [_style_looks + THEME_BARS];a gutter tile (ModGrid): the bars' palette
    swap a
    and a, 7
  .basePal
    or a, e
    jr .setAttribute
  .unselected
    push hl
    ld a, c
    add a, render_pals - render_mask
    ld l, a
    ld h, b
    ld a, [hl]
    or a, e
    pop hl
  .setAttribute
    ld [hli], a
    inc c
    dec d
    jr nz, .attribute
  pop af
  ld l, a
  ld h, 0
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl
  add hl, hl;row * SCRN_VX_B
  ld de, _SCRN0
  add hl, de
  ld d, h
  ld e, l
  ld a, 1
  ldh [rVBK], a
  ld hl, render_map_row
  ld bc, TB_COLS
  call mem_CopyVRAM
  xor a
  ldh [rVBK], a
  ret

;Virtual width IDs: headings 8/7/6/5 px, code bold 4 px, VWF bold from EDITOR.DAT.
DEF HeadingWidths EQU $0000
DEF Heading2Widths EQU $0100
DEF Heading3Widths EQU $0200
DEF Heading4Widths EQU $0300
DEF FixedBoldWidths EQU $0400
DEF VWFBoldWidths EQU $0500
ASSERT HIGH(DATA_BLOCK + DATA_SHIFTS) == HIGH(DATA_BLOCK + DATA_SHIFTS + 6)
ASSERT DATA_BLOCK + DATA_BLOCKS + 16 <= $3E2F, "assets and name undo must precede game metadata"
ASSERT ADD_BLOCK + (ADD_MAX >> 9) == SGB_FILE_BLOCK, "large edits must stop before assets"

_RenderOverlayEnd::

SECTION "Map box layout", ROMX, BANK[1]
;GBC, while a module has the BG map (ModBackground's first call): text row r draws into block r + 4, so a
;box of up to 6 lines (rows 5-12: blocks 9-16, in bank 0 $9340-$96FF and bank 1 $8800-$8E3F) uses tiles the
;module's ($8800-$8FFF bank 0, $9000-$97FF bank 1) leave. EditorDraw draws only the bars and a box meanwhile
MapBoxLayout:
  ld a, [_render_gbc]
  and a
  jr z, .bars
  ld hl, _render_row_blocks+1
  ld a, 5
  ld b, TB_ROWS-2
.block
    ld [hli], a
    inc a
    dec b
    jr nz, .block
.bars
  jp BackgroundBars

;OpenBox (a = 1) and HideBox (a = 0) while a module's map has the BG map on GBC: a box of up to 6 lines
;(MapBoxLayout's blocks) over it. Opening, the scroll snaps to the tiles (the module scrolls it back), the
;cells under the box are saved at $9F00 (window map rows 24-31: unused) and pointed at its rows' blocks
;(row r's block r + 4, palette 0); closing, they're put back
_BoxCells::
  ld c, a
  ldh a, [render_background]
  and a
  ret z
  ld a, [_render_gbc]
  and a
  ret z
  ld a, [_render_box_rows]
  cp 9
  ret nc
  ld b, a
  ld a, [_render_box_top]
  ld e, a
  inc a
  ret z
  push bc
  call RenderWaitDMA;(a row's HBlank DMA goes into whichever bank VBK holds)
  pop bc
  dec c
  jr nz, .cells;c: 0 save, $FF put back
  ldh a, [rSCX]
  and $F8
  ldh [rSCX], a
  ldh a, [rSCY]
  and $F8
  ldh [rSCY], a
  ld [render_target_scy], a
.cells
  xor a
  ldh [box_stash], a
  ld a, $9F
  ldh [box_stash+1], a
  ld a, [_render_box_x]
  ld d, a
  rrca
  rrca
  rrca
  and 31
  ldh [box_first], a
  ld a, [_render_box_w]
  add d
  dec a
  rrca
  rrca
  rrca
  and 31
  ldh [box_last], a
.row;e the screen row, b rows left
  push bc
  ld a, e
  add 4;its block, in bank 1 from 12
  ld d, 0
  cp 12
  jr c, .bank0
  sub 12
  ld d, 8
.bank0
  ld b, a
  add a
  add a
  add b
  add a
  add a
  add 128;its first tile, $8800 mode
  ldh [box_tile], a
  ld a, d
  ldh [box_attr], a
  ldh a, [box_first]
  ld d, a
.col;d the column
  ldh a, [rSCY]
  rrca
  rrca
  rrca
  add e
  and 31
  ld l, a
  ld h, 0
REPT 5
  add hl, hl
ENDR
  ld a, h
  add HIGH($9800)
  ld h, a
  ldh a, [rSCX]
  rrca
  rrca
  rrca
  add d
  and 31
  or l
  ld l, a
  push de
  ldh a, [box_tile]
  add d
  ld b, a
  ldh a, [box_stash]
  ld e, a
  ldh a, [box_stash+1]
  ld d, a
  xor a
  ldh [rVBK], a
  call .cell
  ld a, 1
  ldh [rVBK], a
  ldh a, [box_attr]
  ld b, a
  call .cell
  xor a
  ldh [rVBK], a
  inc de
  ld a, e
  ldh [box_stash], a
  ld a, d
  ldh [box_stash+1], a
  pop de
  ldh a, [box_last]
  cp d
  jr z, .rowDone
  inc d
  jr .col
.rowDone
  pop bc
  inc e
  dec b
  jr nz, .row
  ret
.cell;hl the cell, de its saved copy, b what it shows, c 0 to save, $FF to put back
  ldh a, [rSTAT]
  and STATF_BUSY
  jr nz, .cell
  inc c
  dec c
  jr nz, .back
  ld a, [hl]
  ld [de], a
  ld [hl], b
  ret
.back
  ld a, [de]
  ld [hl], a
  ret

FIXED "Block hash"
;de = the hash of render_src's TB_STRIDE characters, hl = render_block's slot in block_hashes
RenderBlockHash:
  LD_HL_VAR render_src
  ld de, 0
  ld b, TB_STRIDE
.hash
    sla e
    rl d
    jr nc, .rotated
    inc e
.rotated
    ld a, [hli]
    ld c, a
    xor e
    ld e, a
    ld a, c
    add d
    ld d, a
    dec b
    jr nz, .hash
  ld a, [render_block]
  add a
  add LOW(block_hashes)
  ld l, a
  ld a, HIGH(block_hashes)
  adc 0
  ld h, a
  ret
