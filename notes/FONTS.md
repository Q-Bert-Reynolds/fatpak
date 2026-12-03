# Fonts

[Architecture](ARCHITECTURE.md#fonts-and-icons) · [TODO](TODO.md)

The editor draws text as pixels, so fonts can be any width (src/ui/render.asm). `scripts/fonts.py` converts:
- img/ui_font.png, the 8 pixel fixed width font (the on screen keyboard)
- img/fonts/fixed_font.png, the 4 pixel fixed width font for text (40 characters per row), the
  left 4 pixels of each cell
- img/fonts/tiny5mono_font.png, a 6 pixel fixed width font (26 characters per row), not built yet
  (see font selection in [TODO.md](TODO.md))
- img/fonts/vwf_font.png, the variable width font. Glyphs are moved to the left edge of their cell
  and each character's width is its last pixel + 2. Empty glyphs (space) are 4 pixels.

All are 16x16 grids of 8x8 glyphs indexed by character code, dark pixels are drawn.
Styled text uses its own fonts, drawn as they are (not moved left). Their widths are measured from
the images: a fixed width font (headings, fixed bold) is its most common last pixel + 2 wide (a few
glyphs can draw into the gap), VWF bold is each glyph's last pixel + 2 (4 if it's empty), italic
fonts use their upright font's widths:
- img/fonts/heading1_font.png to heading4_font.png, markdown headings 1-4
- img/fonts/fixed_bold_font.png, fixed_italic_font.png, fixed_bold_italic_font.png
- img/fonts/vwf_bold_font.png, vwf_italic_font.png, vwf_bold_italic_font.png

`python3 scripts/fonts.py derive` draws any that are missing from the base fonts (headings stretched with 2
pixel strokes and 1 pixel taller, bold ORed 1 pixel right or stretched in the fixed font, italic's
top 4 rows 1 pixel right), `--force` draws them all again (overwriting edits). Without `derive` it never
writes an image: every run converts every font and writes an .asm only if its content changed (file times
after a git checkout don't say which of an image and its .asm is newer).

The text fonts (all but ui_font.png) are only used for typable ASCII and Latin-1. Their images' codes 0-31 and
127-159 are ignored: the VWF's are ui_font.png's tiles (its rows are menus and bars too), the other fonts'
are blank.

img/ui_font.png is 256 tiles. Tile index matches the character code:
- 0-31: UI glyphs (box drawing, arrows, etc.)
- 32-126: ASCII
- 160-255: Latin-1 (ISO-8859-1), only the accented characters used by translations so far
- "\n" in engine strings is 128
- the text fields' find, replace and close icons are ui_font.png's 141, 157 and 143. In the VWF (1bpp) 132-153
  are the button icons' shading masks, so find and close are copied to 154 and 156 there; replace is 157 in
  both fonts (the OSK's shifted return key in the mono font). In the VWF 158 and 159 are row markers
  (`FIELD_DIM`, `FIELD_RIGHT`), blank with no width
- a menu's marks ▶ ▲ ▼ (13, 29, 28) are a space wide in the VWF and draw over the space after them, so a
  marked line ("▶ text") and the others ("  text") line up in every font
