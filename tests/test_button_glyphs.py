"""The mono artwork is also available to proportional-font UI hints."""
import unittest
from pathlib import Path
from PIL import Image
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from data_file import db_bytes


class ButtonGlyphTest(unittest.TestCase):
    def test_ui_fonts_share_buttons_and_their_shades(self):
        codes = (1, 2, 3, 4, 17, 18, 19, 20, 21, 22, 23)  # scripts/fonts.py's BUTTON_ICONS
        with Image.open(ROOT / 'img/ui_font.png') as image:
            expected = {code: [[3 - image.getpixel(((code % 16) * 8 + x, (code // 16) * 8 + y)) % 4
                                for x in range(8)] for y in range(8)] for code in codes}
        self.assertEqual({p for glyph in expected.values() for row in glyph for p in row}, {0, 1, 2, 3})
        for font, label in [('mono', 'Mono'), ('vwf', 'VWF')]:
            path = ROOT / f'img/fonts/font_{font}.asm'
            glyphs = db_bytes(path, f'Font{label}Glyphs', f'Font{label}Widths')
            widths = db_bytes(path, f'Font{label}Widths')[:256]
            if font == 'vwf':
                masks = db_bytes(path, f'Font{label}IconMasks')
                self.assertEqual(len(masks), len(codes) * 16)
            for index, (code, pixels) in enumerate(expected.items()):
                with self.subTest(font=font, code=code):
                    occupied = [sum(128 >> x for x, p in enumerate(row) if p) for row in pixels]
                    self.assertEqual(list(glyphs[code * 8:code * 8 + 8]), occupied)
                    self.assertEqual(widths[code], 9 if font == 'vwf' else 8)
                    if font == 'vwf':
                        for y in range(8):
                            dim = masks[index * 8 + y]
                            accent = masks[(len(codes) + index) * 8 + y]
                            for x in range(8):
                                bit = 128 >> x
                                value = (int(bool(occupied[y] & bit) and not (dim & bit)) |
                                         int(bool(occupied[y] & bit) and not (accent & bit)) << 1)
                                self.assertEqual(value, pixels[y][x])


if __name__ == '__main__':
    unittest.main()
