"""Converts 128x128 font PNGs (16x16 glyphs of 8x8, indexed by character code) for the editor's
row renderer: 8 bytes of 1bpp glyph rows per character and a width table.
Dark pixels (palette index 0 or 1) are drawn, everything else is background.
Button icons retain all four indexed shades as occupancy and shading masks.

img/ui_font.png            -> img/fonts/font_mono.asm, every glyph 8 pixels wide
img/fonts/fixed_font.png   -> img/fonts/font_fixed.asm, every glyph 4 pixels wide (left 4 pixels of the cell)
img/fonts/vwf_font.png     -> img/fonts/font_vwf.asm, glyphs moved to the left edge,
                              width = last pixel + 2 (1 pixel gap), empty glyphs (space) are 4

Styled fonts (bold, italic, markdown headings) are PNGs too, drawn as they are (not moved left).
Their widths go to img/fonts/styled_widths.asm: fixed fonts use constant IDs (widths 8..4),
a proportional font uses a 256-byte table with each
glyph's last pixel + 2 (4 if it's empty). Italic fonts use their upright font's widths.
`python3 scripts/fonts.py derive` draws any that are missing from the base fonts (--force redraws them all):
  headings 1-4: the fixed font stretched (columns 2,3,2,1 / 2,2,2,1 / 2,1,2,1 / 1,2,1,1 pixels wide),
                1 pixel taller (row 3 twice, row 0 dropped unless it's used)
  fixed bold: stretched 2,1,2,1, VWF bold: ORed 1 pixel right
  italic: the top 4 rows 1 pixel right (after bold)
"""
import os
import sys
from PIL import Image

FONTS = [ # png, asm, label, width (0 = proportional)
  ("img/ui_font.png", "img/fonts/font_mono.asm", "FontMono", 8),
  ("img/fonts/fixed_font.png", "img/fonts/font_fixed.asm", "FontFixed", 4),
  ("img/fonts/vwf_font.png", "img/fonts/font_vwf.asm", "FontVWF", 0),
]
EMPTY_WIDTH = 4
# Only typable ASCII and Latin-1 come from the text fonts' images. Their other codes (UI_CODES) are the UI's: in the
# VWF (menus, bars) img/ui_font.png's tiles, in the other fonts blank
UI_CODES = tuple(range(32)) + tuple(range(127, 160))
# A menu's marks (src/app/dialogs.c's Choose): ▶, ▼, ▲ as wide as a space in the VWF, drawn over the space after
# them, so "▶ text" lines up with "  text" in every font
MENU_MARKS = (13, 28, 29)
# The text fields' icons (src/ui/panel.c, modules/lib/field.c; constants.asm's ICON_FIND, ICON_REPLACE, ICON_CLOSE)
# are img/ui_font.png's 141, 157 and 143, 1bpp in the VWF. Its 132-153 hold the button icons' shading masks, so
# the find and close icons move to 154 and 156 there; FIELD_DIM and FIELD_RIGHT are a row's markers: no width
FIELD_ICONS = {154: 141, 156: 143}
FIELD_MARKERS = (158, 159)

STYLED = [ # png, asm, label
  ("img/fonts/heading1_font.png", "img/fonts/font_h1.asm", "FontH1"),
  ("img/fonts/heading2_font.png", "img/fonts/font_h2.asm", "FontH2"),
  ("img/fonts/heading3_font.png", "img/fonts/font_h3.asm", "FontH3"),
  ("img/fonts/heading4_font.png", "img/fonts/font_h4.asm", "FontH4"),
  ("img/fonts/fixed_bold_font.png", "img/fonts/font_fixed_bold.asm", "FontFixedBold"),
  ("img/fonts/fixed_italic_font.png", "img/fonts/font_fixed_italic.asm", "FontFixedItalic"),
  ("img/fonts/fixed_bold_italic_font.png", "img/fonts/font_fixed_bold_italic.asm", "FontFixedBoldItalic"),
  ("img/fonts/vwf_bold_font.png", "img/fonts/font_vwf_bold.asm", "FontVWFBold"),
  ("img/fonts/vwf_italic_font.png", "img/fonts/font_vwf_italic.asm", "FontVWFItalic"),
  ("img/fonts/vwf_bold_italic_font.png", "img/fonts/font_vwf_bold_italic.asm", "FontVWFBoldItalic"),
]
STYLED_WIDTHS_ASM = "img/fonts/styled_widths.asm"
STYLED_WIDTHS = [ # label, png, fixed width (else proportional), in the order the engine's pages are
  ("HeadingWidths", "img/fonts/heading1_font.png", True),
  ("Heading2Widths", "img/fonts/heading2_font.png", True),
  ("Heading3Widths", "img/fonts/heading3_font.png", True),
  ("Heading4Widths", "img/fonts/heading4_font.png", True),
  ("FixedBoldWidths", "img/fonts/fixed_bold_font.png", True),
  ("VWFBoldWidths", "img/fonts/vwf_bold_font.png", False),
]
STRETCH = [ # pixels each of a fixed glyph's 4 columns becomes
  (2, 3, 2, 1), (2, 2, 2, 1), (2, 1, 2, 1), (1, 2, 1, 1),
]


def glyph_rows(img, code):
  cx, cy = (code % 16) * 8, (code // 16) * 8
  rows = []
  for y in range(8):
    bits = 0
    for x in range(8):
      if img.getpixel((cx + x, cy + y)) < 2:
        bits |= 0x80 >> x
    rows.append(bits)
  return rows


def button_pixels():
  """2bpp palette indices, in the same dark-to-light order as img2rgbds.py."""
  with Image.open("img/ui_font.png") as image:
    icons = {code: [[3 - image.getpixel(((code % 16) * 8 + x, (code // 16) * 8 + y)) % 4
                     for x in range(8)] for y in range(8)] for code in range(1, 9)}
  for code, parts in {129: (5, 6), 130: (7, 8), 131: (5, 6, 7, 8)}.items():
    icons[code] = [[0] * 8 for _ in range(8)]
    for part in parts:
      icons[code] = [[a | b for a, b in zip(row, source)]
                     for row, source in zip(icons[code], icons[part])]
  return icons


def icon_mask(pixels, include):
  return [sum(128 >> x for x, color in enumerate(row) if include(color)) for row in pixels]


def font_glyphs(png, fixed_width):
  """returns the glyphs (8 rows each) and widths of a base font, as the engine draws them"""
  img = Image.open(png)
  ui = Image.open("img/ui_font.png")
  glyphs = []
  widths = []
  for code in range(256):
    if code in UI_CODES and png != "img/ui_font.png":
      rows = glyph_rows(ui, code) if png == "img/fonts/vwf_font.png" else [0] * 8
    else:
      rows = glyph_rows(img, code)
    used = 0
    for row in rows:
      used |= row
    if fixed_width:
      width = fixed_width
    elif not used:
      width = EMPTY_WIDTH
    else:
      left = 0
      while not used & (0x80 >> left):
        left += 1
      rows = [(row << left) & 0xFF for row in rows]
      used = (used << left) & 0xFF
      right = 7
      while not used & (0x80 >> right):
        right -= 1
      width = min(right + 2, 8)
    glyphs.append(rows)
    widths.append(width)
  # Icons preserve all four source shades. Ordinary characters remain 1bpp.
  if png in ("img/ui_font.png", "img/fonts/vwf_font.png"):
    icons = button_pixels()
    for index, (code, pixels) in enumerate(icons.items()):
      glyphs[code] = icon_mask(pixels, lambda color: color != 0)
      widths[code] = 8 if fixed_width else 9
      if not fixed_width:
        # Unused C1 control slots hold the two shading masks. Together with
        # the occupancy glyph these retain each original 2bpp color index.
        glyphs[132 + index] = icon_mask(pixels, lambda color: color == 2)
        glyphs[143 + index] = icon_mask(pixels, lambda color: color == 1)
  if png in ("img/ui_font.png", "img/fonts/vwf_font.png"):
    with Image.open("img/ui_font.png") as ui:
      for code, tile in FIELD_ICONS.items():
        if fixed_width:
          continue
        rows = glyph_rows(ui, tile)
        if not fixed_width:
          used = 0
          for row in rows:
            used |= row
          left = 0
          while not used & (0x80 >> left):
            left += 1
          rows = [(row << left) & 0xFF for row in rows]
          right = 7
          while not (used << left) & (0x80 >> right):
            right -= 1
          widths[code] = right + 2
        glyphs[code] = rows
    if not fixed_width:
      for code in FIELD_MARKERS:
        glyphs[code] = [0] * 8
        widths[code] = 0
  if not fixed_width:
    for code in MENU_MARKS:
      widths[code] = EMPTY_WIDTH
  return glyphs, widths


def write_if_changed(path, text):
  """writes a generated file only if its text changed (no rebuild otherwise); git checkouts leave file times
  saying nothing about which of a PNG and its .asm is newer, so every run converts every font"""
  if os.path.isfile(path):
    with open(path, encoding="utf8") as file:
      if file.read() == text:
        print(f'Skipping "{path}". Generated font is up to date.')
        return
  with open(path, "w", encoding="utf8") as file:
    file.write(text)
  print(f'Wrote "{path}".')


def write_asm(png, asm, label, glyphs, widths=None):
  lines = [f"; generated by fonts.py from {png}\n", f"{label}Glyphs:\n"]
  for code, rows in enumerate(glyphs):
    lines.append("  DB " + ",".join(f"${row:02X}" for row in rows) + f" ;{code}\n")
  if widths:
    lines.append(f"{label}Widths:\n")
    for i in range(0, 256, 16):
      lines.append("  DB " + ",".join(str(w) for w in widths[i:i + 16]) + "\n")
  write_if_changed(asm, "".join(lines))


def convert(png, asm, label, fixed_width):
  glyphs, widths = font_glyphs(png, fixed_width)
  write_asm(png, asm, label, glyphs, widths)


def stretch(row, columns):
  bits, x = 0, 0
  for col, width in enumerate(columns):
    if row & (0x80 >> col):
      bits |= ((0xFF << (8 - width)) & 0xFF) >> x
    x += width
  return bits


def heading(rows, level):
  if not rows[0]:
    rows = rows[1:4] + rows[3:8] # 1 pixel taller: row 3 twice
  return [stretch(row, STRETCH[level - 1]) for row in rows]


def bold(rows, fixed):
  return [stretch(row, STRETCH[2]) for row in rows] if fixed else [row | row >> 1 for row in rows]


def italic(rows):
  return [row >> 1 for row in rows[:4]] + rows[4:]


def derive(force):
  fixed, _ = font_glyphs(FONTS[1][0], FONTS[1][3])
  vwf, _ = font_glyphs(FONTS[2][0], FONTS[2][3])
  styles = [lambda g, n=n: heading(g, n) for n in range(1, 5)]
  for base, is_fixed in ((fixed, True), (vwf, False)):
    styles += [lambda g, b=base, f=is_fixed: bold(g, f), lambda g: italic(g), lambda g, f=is_fixed: italic(bold(g, f))]
  bases = [fixed] * 4 + [fixed] * 3 + [vwf] * 3
  palette = Image.open(FONTS[1][0]).getpalette()
  for (png, _, _), base, style in zip(STYLED, bases, styles):
    if os.path.isfile(png) and not force:
      print(f'Skipping "{png}", it exists (--force draws it again).')
      continue
    img = Image.new("P", (128, 128), 3)
    img.putpalette(palette)
    for code, rows in enumerate(base):
      for y, row in enumerate(style(rows)):
        for x in range(8):
          if row & (0x80 >> x):
            img.putpixel(((code % 16) * 8 + x, (code // 16) * 8 + y), 0)
    img.save(png)
    print(f'Drew "{png}".')


FOUR_PIXEL = ("img/fonts/fixed_font.png", "img/fonts/fixed_bold_font.png") # the SNES draws them in 4 pixel cells
warned = set()


def styled_glyphs(png):
  """a styled font's glyphs: its image's typable ASCII and Latin-1, the rest blank; a 4 pixel font's cut to its
  cell's left 4 pixels (each glyph that drew past them named, to be fixed in the image)"""
  img = Image.open(png)
  glyphs = [[0] * 8 if code in UI_CODES else glyph_rows(img, code) for code in range(256)]
  if png in FOUR_PIXEL:
    wide = [code for code, rows in enumerate(glyphs) if any(row & 0x0F for row in rows)]
    if wide and png not in warned:
      warned.add(png)
      print(f'Warning: "{png}" draws past 4 pixels in ' + ", ".join(f"{code} ({chr(code)})" for code in wide)
            + ": cut to 4.")
    if wide:
      glyphs = [[row & 0xF0 for row in rows] for rows in glyphs]
  return glyphs


def convert_styled(png, asm, label):
  write_asm(png, asm, label, styled_glyphs(png))


def styled_widths(png, fixed):
  extents = []
  for rows in styled_glyphs(png):
    used = 0
    for row in rows:
      used |= row
    extents.append(max(x for x in range(8) if used & (0x80 >> x)) + 2 if used else 0)
  if fixed:
    used = [e for e in extents if e]
    width = max(set(used), key=used.count)
    return [width] * 256
  return [e or EMPTY_WIDTH for e in extents]


def write_styled_widths():
  lines = ["; generated by fonts.py: virtual fixed-width IDs, then VWF widths\n"]
  for index, (label, png, fixed) in enumerate(STYLED_WIDTHS):
    widths = styled_widths(png, fixed)
    if fixed:
      assert widths == [8 - index] * 256
      lines.append(f"DEF {label} EQU ${index * 256:04X} ; fixed {widths[0]}\n")
      continue
    lines.append(f"{label}: ;{png}\n")
    for i in range(0, 256, 16):
      lines.append("  DB " + ",".join(str(w) for w in widths[i:i + 16]) + "\n")
  write_if_changed(STYLED_WIDTHS_ASM, "".join(lines))


def main():
  if "derive" in sys.argv:
    derive("--force" in sys.argv)
  for png, asm, label, fixed_width in FONTS:
    convert(png, asm, label, fixed_width)
  for png, asm, label in STYLED:
    convert_styled(png, asm, label)
  write_styled_widths()


if __name__ == "__main__":
  main()
