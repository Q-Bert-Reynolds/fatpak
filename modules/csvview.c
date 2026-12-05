// CSVVIEW: a .csv file as a table, read only (notes/SPREADSHEET.md, stage 1). The host (src/browser/viewer.c's
// ShowFileView) opens the file, draws the header, sets the 4 px fixed font and styled rows. Text row 0 is the
// frozen column header (each column's letters and as much of record 1 as fits), the rest are records, each
// cell CELL characters and a dim separator ('>' when its text is cut), the record's number at the right edge.
// A file up to FILE_BLOCKS is read whole into PSRAM (ModLoad), a bigger one through ModRead; the records' starts
// are indexed in PSRAM once (kept across the menu in the context). UTF-8 is shown
// as Latin-1 where it can be, anything else as a dim '?'; a quoted field's newline is a dim '/'.
// D-pad (or arrows): a cell; B held (Page Up/Down, Home/End): a page of rows or columns, Ctrl+Home/End the
// first and last cells; A held (or Shift) with them: a range from the anchor. Start: the host's menu.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "view.h"

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
#define FILE_BLOCK 0x0200 // PSRAM (the viewers' blocks): the file, if it fits (128 KiB)
#define FILE_BLOCKS 256
#define INDEX_LOADED 0x0300 // each record's start (4 bytes), then the file's end: after the file
#define INDEX_STREAMED 0x0200 // or all of them for a file read through ModRead
#define LAST_BLOCK 0x03FE
#define CELL 11 // characters a cell, then its separator
#define PLAIN (STYLE_TEXT << 4 | 4) // tile_attrs: style and width
#define DIM (STYLE_MARK << 4 | 4)
#define HEAD (STYLE_BOLD << 4 | 4)
#define LETTER (STYLE_KEYWORD << 4 | 4)
#define END_OF_FILE 0xFFFF // Next's and Field's

static ViewContext* v;
static unsigned int records, columns, row, col, top, left, arow, acol; // the active cell, the view's corner, the anchor
static unsigned char ranged, rows, stride, cells, gutter; // text rows (the header's too), characters a row
static unsigned char panel, sgbfs; // ModPanel's result: the cell's row (else the footer has it); SGB fullscreen
static const unsigned char* buttons; // held (ModDriver(0x44)), and the keyboard's modifiers
static const unsigned char* modifiers;
static unsigned long pos, size; // the next byte
static unsigned int index, max_records, window; // the index's first block, the window's block (0 unknown)
static unsigned char loaded, have, at, cut; // the file's in PSRAM; buf's bytes and the next; a field's text didn't fit
static unsigned char buf[MODULE_SOURCE_CHUNK];
static char text[MAX_ROW_STRIDE + 1], styles[MAX_ROW_STRIDE];

static void Seek(unsigned long offset) {
  pos = offset;
  have = at = 0;
}

static void Select(unsigned int block) {
  if (block != window) Window(block);
  window = block;
}

// the file's next byte, END_OF_FILE after its last
static unsigned int Next(void) {
  if (loaded) {
    if (pos >= size) return END_OF_FILE;
    Select(FILE_BLOCK + (unsigned int)(pos >> 9));
    return WINDOW[(unsigned int)pos++ & 511];
  }
  if (at == have) {
    window = 0; // (ModRead uses the window)
    have = ModRead(pos, (char*)buf, MODULE_SOURCE_CHUNK);
    if (!have) return END_OF_FILE;
    pos += have;
    at = 0;
  }
  return buf[at++];
}

static void Put(unsigned int record, unsigned long offset) {
  Select(index + (record >> 7));
  ((unsigned long*)WINDOW)[record & 127] = offset;
}

static unsigned long Start(unsigned int record) {
  Select(index + (record >> 7));
  return ((unsigned long*)WINDOW)[record & 127];
}

static unsigned char state; // Scan's: 0 a field's start, 1 unquoted, 2 quoted, 3 a quote in a quoted field
static unsigned int fields; // the record's so far

// [p, end) scanned on from state and fields: returns just past a newline outside quotes, or end. A comma counts a
// field; a quote opens a field only at its start ("" in a quoted field is a quote). (In asm: the C took ~400
// cycles a byte with SDCC's code, a 64 KB file ~6 s on DMG)
static const unsigned char* ScanTo(const unsigned char* p, const unsigned char* end) __naked {
  p; end;
  __asm
	ld	h, d
	ld	l, e
	ld	a, [_state]
	ld	e, a ;// e = state, hl = p, bc = end
.loop:
	ld	a, l
	cp	a, c
	jr	nz, .byte
	ld	a, h
	cp	a, b
	jr	z, .done
.byte:
	ld	a, [hl+]
	ld	d, a
	ld	a, e
	cp	a, 2
	jr	nz, .unquoted
	ld	a, d ;// in quotes: only a quote matters
	cp	a, 34
	jr	nz, .loop
	ld	e, 3
	jr	.loop
.unquoted:
	ld	a, d
	cp	a, 34
	jr	nz, .comma
	ld	a, e
	cp	a, 3
	jr	z, .open ;// "" in a quoted field
	or	a, a
	jr	nz, .text ;// a quote in an unquoted field is text
.open:
	ld	e, 2
	jr	.loop
.comma:
	cp	a, 44
	jr	nz, .newline
	ld	a, [_fields]
	add	a, 1
	ld	[_fields], a
	ld	a, [_fields+1]
	adc	a, 0
	ld	[_fields+1], a
	ld	e, 0
	jr	.loop
.newline:
	cp	a, 10
	jr	nz, .text
	ld	e, 0
	jr	.done
.text:
	ld	a, e
	cp	a, 3
	jr	z, .loop ;// (text after a closing quote)
	ld	e, 1
	jr	.loop
.done:
	ld	a, e
	ld	[_state], a
	ld	b, h
	ld	c, l
	ret
  __endasm;
}

// every record's start (ScanTo), the widest record's fields, columns. A block (or ModRead's chunk) at a time:
// the 32-bit offset only at a record's end
static void Scan(void) {
  unsigned long base = 0; // the chunk's offset
  const unsigned char *p, *from, *end;
  unsigned int n, block = FILE_BLOCK;
  unsigned char tick = 0;
  records = columns = 0;
  state = 0;
  fields = 1;
  Put(0, 0);
  while (base < size) {
    if (loaded) {
      n = size - base > 512 ? 512 : (unsigned int)(size - base);
      from = WINDOW;
    }
    else {
      if (!(n = ModRead(base, (char*)buf, MODULE_SOURCE_CHUNK))) break;
      from = buf;
    }
    window = 0;
    if (loaded) Select(block);
    for (p = from, end = from + n; p != end;) {
      p = ScanTo(p, end);
      if (state || p[-1] != '\n') continue; // (the chunk's end)
      if (fields > columns) columns = fields;
      fields = 1;
      Put(++records, base + (unsigned int)(p - from));
      if (records == max_records) return;
      if (!++tick) {
        ModProgress(Str(S_CSV_READING)); // (the box shows only after 5 s)
        window = 0; // (drawing reads the fonts through the window)
      }
      if (loaded) Select(block); // (Put moved it)
    }
    base += n;
    ++block;
  }
  if (base != Start(records)) { // the last record has no newline
    if (fields > columns) columns = fields;
    Put(++records, base);
  }
}

// c (a byte, or a Latin-1 character) at text[x] if it's still in the cell (w left), else the cell's cut
static unsigned char x, w;
static void Emit(unsigned char c, unsigned char style) {
  if (!w) { cut = 1; return; }
  text[x] = c;
  styles[x++] = style;
  --w;
}

// the next field's text from text[x], at most w characters (0: skip it); returns what ended it: ',', '\n'
// or END_OF_FILE
static unsigned int Field(void) {
  unsigned int c;
  unsigned char quoted = 0, first = 1;
  cut = 0;
  while (1) {
    if ((c = Next()) == END_OF_FILE) return c;
    if (quoted) {
      if (c == '"') {
        if ((c = Next()) != '"') { // the closing quote
          quoted = 0;
          if (c == END_OF_FILE) return c;
          goto unquoted;
        }
      }
      else if (c == '\n') { Emit('/', DIM); continue; } // (the 4 px font has no pilcrow)
    }
    else {
unquoted:
      if (c == ',' || c == '\n') return c;
      if (c == '"' && first) { quoted = 1; first = 0; continue; }
    }
    first = 0;
    if (c == '\r') continue;
    if (c < 0x80) Emit((unsigned char)c, PLAIN);
    else if (c == 0xC2 || c == 0xC3) { // Latin-1
      unsigned int next = Next();
      if (next == END_OF_FILE) return next;
      Emit((unsigned char)((c << 6) | (next & 0x3F)), PLAIN);
    }
    else if (c >= 0xC0) Emit('?', DIM); // another character: its continuation bytes are skipped
  }
}

// column n's letters at text[x], as wide as they are (A..Z, AA..)
static void Letters(unsigned int n) {
  char t[4];
  unsigned char k = 0;
  unsigned int q;
  while (1) {
    for (q = 0; n >= 26; ++q) n -= 26;
    t[k++] = 'A' + (unsigned char)n;
    if (!q) break;
    n = q - 1;
  }
  while (k) Emit(t[--k], LETTER);
}

// cell k's first character column (no SDCC helper for the multiply)
static unsigned char CellX(unsigned char k) {
  unsigned char cx = 0;
  while (k--) cx += CELL + 1;
  return cx;
}

// text row y: the header (0) or record top + y - 1, its cells from column left, the gutter
static void Row(unsigned char y) {
  unsigned int record = top + y - 1, c = ',', n;
  unsigned char k, i, end, from;
  char digits[6];
  for (i = 0; i < stride; ++i) { text[i] = ' '; styles[i] = PLAIN; }
  if (!y) record = 0;
  window = 0; // (the host's drawing moved it)
  if (record < records) {
    Seek(Start(record));
    for (n = 0; n < left && c == ','; ++n) { w = 0; c = Field(); } // (skipped)
    for (k = 0, x = 0; k < cells; ++k) {
      end = x + CELL;
      if (!y) { // the header: the letters, then record 1's text in bold
        w = CELL;
        Letters(left + k);
        Emit(' ', PLAIN);
      }
      w = end - x;
      from = x;
      cut = 0;
      if (c == ',') c = Field();
      if (!y) for (i = from; i < x; ++i) if (styles[i] == PLAIN) styles[i] = HEAD;
      text[end] = cut ? '>' : '|';
      styles[end] = DIM;
      x = end + 1;
    }
  }
  x = stride - gutter; // the gutter: drawn like the bars (ModGrid), a | before it in SGB fullscreen
  if (sgbfs) text[x] = '|';
  if (!y) text[stride - 1] = '#';
  else if (record < records) { // its number, against the right edge
    *PutNumber(digits, (unsigned long)record + 1) = 0;
    for (i = 0; digits[i]; ++i);
    for (k = 0; k < i; ++k) text[stride - i + k] = digits[k];
  }
  for (; x < stride; ++x) styles[x] = sgbfs ? DIM : PLAIN;
  text[stride] = 0;
  ModText(y, 0, text);
  ModStyle(y, styles);
}

static void Page(void) {
  unsigned char y;
  for (y = 0; y < rows; ++y) Row(y);
}

// the active cell's text from text[at] (to the row's end), a dim hint if it's empty
static void Cell(unsigned char at) {
  unsigned int c = ',', n;
  window = 0;
  Seek(Start(row));
  for (n = 0; n < col && c == ','; ++n) { w = 0; c = Field(); }
  x = at;
  w = stride - 1 - at;
  if (c == ',') Field();
  if (x == at) {
    text[x++] = FIELD_DIM;
    x = (unsigned char)(ModString(text + x, S_CSV_EMPTY) - text);
  }
  text[x] = 0;
}

// the active cell's address, or the range's, in the footer, its text in the field row; the cells highlighted
static void Show(void) {
  unsigned int r1 = row, r2 = row, c1 = col, c2 = col, r;
  unsigned char y, a, b;
  char* end;
  if (ranged) {
    if (arow < r1) r1 = arow; else r2 = arow;
    if (acol < c1) c1 = acol; else c2 = acol;
  }
  ModSelect(0xFF, 0, 0);
  ModSelect(0 | MOD_KEEP, 0, 0xFF); // the column header, like the bars
  for (r = r1; r <= r2; ++r) {
    if (r < top || r >= top + rows - 1) continue;
    y = (unsigned char)(r - top) + 1;
    if (c2 < left || c1 >= left + cells) continue;
    a = c1 < left ? 0 : CellX((unsigned char)(c1 - left));
    b = c2 - left >= cells ? CellX(cells) - 1 : CellX((unsigned char)(c2 - left)) + CELL;
    ModSelect(y | MOD_KEEP, a, b);
  }
  x = 0;
  w = 30;
  Letters(c1);
  end = PutNumber(text + x, (unsigned long)r1 + 1);
  if (ranged) {
    x = (unsigned char)(end - text) + 1;
    *end = ':';
    Letters(c2);
    end = PutNumber(text + x, (unsigned long)r2 + 1);
  }
  *end = 0;
  if (panel & PANEL_ROWS) ModText(MOD_STATUS, 1, text);
  else { // the cell's text after it (SGB fullscreen: no field row)
    *end++ = ' ';
    *end++ = ' ';
    Cell((unsigned char)(end - text));
    ModText(MOD_STATUS, 1, text);
    return;
  }
  Cell(1); // the field row: the cell's text, as the find bar's
  text[0] = ' ';
  ModText(MOD_FIELD, 0, text);
  ModField(MOD_FIELD, 0xFF);
}

unsigned char ModuleMain(ViewContext* context) {
  unsigned int r, c, page;
  unsigned char key, shift, across;
  v = context;
  sgbfs = *(const unsigned char*)ModDriver(0x43) & SYS_INFO_SGBFS;
  stride = sgbfs ? MAX_ROW_STRIDE - 2 : 40; // (the SNES draws a row's first 248 pixels: 62 columns)
  buttons = (const unsigned char*)ModDriver(0x44);
  modifiers = (const unsigned char*)ModDriver(0x45);
  size = v->size;
  loaded = size <= (unsigned long)FILE_BLOCKS * 512;
  index = loaded ? INDEX_LOADED : INDEX_STREAMED;
  max_records = (LAST_BLOCK + 1 - index) * 128 - 1;
  if (!v->records) {
    if (loaded) {
      ModuleLoad load;
      load.block = FILE_BLOCK;
      load.blocks = FILE_BLOCKS;
      if (ModLoad(v->name, &load)) return 1; // (FR_DISK_ERR: the host reports it)
    }
    Scan();
    v->records = records;
    v->columns = columns;
    v->row = v->col = v->top_row = v->left_col = 0;
    v->ranged = 0;
  }
  records = v->records;
  columns = v->columns;
  row = v->row;
  col = v->col;
  top = v->top_row;
  left = v->left_col;
  arow = v->anchor_row;
  acol = v->anchor_col;
  ranged = v->ranged;
  for (gutter = 2, r = records; r >= 10; ++gutter) { // a space and the last record's digits, whole tiles
    for (c = 0; r >= 10; ++c) r -= 10;
    r = c;
  }
  if (!sgbfs) gutter = (gutter + 1) & ~1; // whole tiles on the GB (drawn like the bars), a | and the digits on the SNES
  ModGrid(1, gutter >> 1); // the header row put, the gutter like the bars (160x144)
  panel = ModPanel(1 | PANEL_VIEW); // the cell's row above the footer
  rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  for (cells = 0, key = stride - gutter; key >= CELL + 1; ++cells) key -= CELL + 1;
  if (row >= top + rows - 1) top = row - (rows - 2);
  if (col >= left + cells) left = col - (cells - 1);
  Page();
  ModHideBox(); // the host's loading box
  Show();
  while (1) {
    key = ModKey(); // every frame, 0 for none
    if (!key) continue;
    if (key == KEY_MENU) {
      v->row = row;
      v->col = col;
      v->top_row = top;
      v->left_col = left;
      v->anchor_row = arow;
      v->anchor_col = acol;
      v->ranged = ranged;
      ModPanel(0);
      ModGrid(0, 0);
      return VIEW_MENU;
    }
    shift = (*buttons & PADF_A) || (*modifiers & KB_MOD_SHIFT);
    if (*buttons & PADF_B) { // B held: pages
      if (key == KEY_UP) key = KEY_PAGE_UP;
      else if (key == KEY_DOWN) key = KEY_PAGE_DOWN;
      else if (key == KEY_LEFT) key = KEY_HOME;
      else if (key == KEY_RIGHT) key = KEY_END;
    }
    r = row;
    c = col;
    page = rows - 1;
    if (key == KEY_UP) { if (r) --r; }
    else if (key == KEY_DOWN) { if (r + 1 < records) ++r; }
    else if (key == KEY_LEFT) { if (c) --c; }
    else if (key == KEY_RIGHT) { if (c + 1 < columns) ++c; }
    else if (key == KEY_PAGE_UP) r = r > page ? r - page : 0;
    else if (key == KEY_PAGE_DOWN) r = r + page < records ? r + page : records - 1;
    else if (key == KEY_HOME) {
      if (*modifiers & KB_MOD_CTRL) r = c = 0;
      else if (*buttons & PADF_B) c = c > cells ? c - cells : 0; // the pad's: a page of columns
      else c = 0;
    }
    else if (key == KEY_END) {
      if (*modifiers & KB_MOD_CTRL) { r = records - 1; c = columns - 1; }
      else if (*buttons & PADF_B) c = c + cells < columns ? c + cells : columns - 1;
      else c = columns - 1;
    }
    else if (key == KEY_ENTER) { // a tap of A: the one cell
      if (ranged) { ranged = 0; Show(); }
      continue;
    }
    else continue;
    if (shift) {
      if (!ranged) { arow = row; acol = col; ranged = 1; }
    }
    else ranged = 0;
    row = r;
    col = c;
    across = 0;
    if (col < left) { left = col; across = 1; }
    else if (col >= left + cells) { left = col - (cells - 1); across = 1; }
    if (across) { // every row again
      if (row < top) top = row;
      else if (row >= top + rows - 1) top = row - (rows - 2);
      Page();
    }
    else if (row + 1 == top) { // a row at a time, so the screen ring keeps its drawn rows; the header again
      --top;
      ModScroll(0);
      Row(0);
      Row(1);
    }
    else if (row == top + rows - 1) {
      ++top;
      ModScroll(1);
      Row(0);
      Row(rows - 1);
    }
    else if (row < top || row >= top + rows - 1) {
      top = row < top ? row : row - (rows - 2);
      Page();
    }
    Show();
  }
}
