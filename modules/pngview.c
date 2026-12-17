// PNGVIEW: the PNG editor's cell view (lib/pngdoc.h, lib/pngshow.h): the image on the BG map, a cursor sprite on a
// cell, which the d-pad moves (four cells with B held), the view gliding after it. A uses A's tool on the cell:
// the pencil stamps the copied cell there (held while moving: each cell on the way, one undo step), or with
// nothing copied opens the pixel view on it (PNGEDIT.MOD); the fill stamps it over the matching cells joined to
// it (the same tile and palette); the picker copies the cell, then the pencil again. Select: the tool panel,
// Ctrl+Z and Ctrl+Y: PNGDO.MOD's. Start: the host's menu (VIEW_MENU). SGB fullscreen: PNGSGB.MOD instead.
// First it says why PNGLOAD.MOD couldn't read the file (then the editor closes), and carries out what the menu
// chose (PngDispatch).
#include "lib/pngshow.h"
#include "lib/text.h"


static char text[48];
static unsigned char view_rows, stroke, zoom;
static unsigned int max_x, max_y; // the camera's limit (an image smaller than the view: its centred place)
static unsigned int pixels[64];

static void Say(unsigned int id) { ModText(MOD_STATUS, 1, Str(id)); }

// "160x144 90 tiles" (a GIF: " 2/4", its frame), " *" after unsaved edits
static void Footer(void) {
  char* end = PutNumber(text, png.width);
  *end++ = 'x';
  end = PutNumber(end, png.height);
  *end++ = ' ';
  end = PutNumber(end, s.tiles);
  *end++ = ' ';
  end = PutText(end, Str(S_PNG_CELLS));
  if (png.type == PNG_GIF) { // its frame
    *end++ = ' ';
    end = PutNumber(end, s.frame + 1);
    *end++ = '/';
    end = PutNumber(end, s.frames);
  }
  if (m->dirty) end = PutText(end, " *");
  *end = 0;
  ModText(MOD_STATUS, 1, text);
}

// a box until a key; closes the editor
static unsigned char Report(unsigned int id) {
  ModBox(Str(id));
  while (!ModKey());
  ModHideBox();
  return 0;
}

// the view's range: an image smaller than it centred, else 0 to the image less the view
static void Range(unsigned int image, unsigned int view, int* at, unsigned int* max) {
  if (image <= view) *at = (int)(*max = (unsigned int)-(int)((view - image) >> 1));
  else {
    *max = image - view;
    if (*at < 0 || *at > (int)*max) *at = 0;
  }
}

// --- Editing -------------------------------------------------------------------------------------

// the copied cell into cell x, y (an undo step, joined: part of the last one); its tile and cell drawn
static void Stamp(unsigned char x, unsigned char y, unsigned char joined) {
  unsigned char i, *p = PngAt(PNG_CLIP, 0);
  for (i = 0; i < 64; ++i, p += 2) pixels[i] = p[0] | (unsigned int)p[1] << 8;
  PngPush(x, y, joined);
  PngCell(x, y, pixels, 1);
  if (PngRefresh(x, y)) {
    ShowTile(*PngAt(PNG_MAP, PngCellIndex(x, y)));
    ShowPut(x, y);
  }
}

static unsigned int Key(unsigned char x, unsigned char y) { // what a fill matches: the cell's tile and palette
  unsigned int k = PngCellIndex(x, y);
  return (unsigned int)*PngAt(PNG_MAP, k) << 8 | *PngAt(PNG_ATTR, k);
}

// the cells matching the cursor's joined to it, given the copy: each queued once (marked by the stamp, which
// changes it; a cell the copy already matches stops it), counted first: no more than the undo steps there are
static void Fill(void) {
  unsigned int head = 0, tail, old = Key(s.x, s.y), n, i;
  unsigned char x, y, pass, *q;
  for (pass = 0; pass < 2; ++pass) {
    head = 0;
    tail = 1;
    q = PngAt(PNG_QUEUE, 0);
    q[0] = s.x;
    q[1] = s.y;
    *PngAt(PNG_ATTR, PngCellIndex(s.x, s.y)) |= 0x80; // (bit 7: queued)
    while (head != tail) {
      q = PngAt(PNG_QUEUE, head++ << 1);
      x = q[0];
      y = q[1];
      for (i = 0; i < 4; ++i) {
        unsigned char nx = x, ny = y;
        if (i == 0) { if (!x) continue; --nx; }
        else if (i == 1) { if (x + 1 >= s.cols) continue; ++nx; }
        else if (i == 2) { if (!y) continue; --ny; }
        else { if (y + 1 >= s.rows) continue; ++ny; }
        if (Key(nx, ny) != old) continue; // (queued ones have bit 7)
        *PngAt(PNG_ATTR, PngCellIndex(nx, ny)) |= 0x80;
        q = PngAt(PNG_QUEUE, tail++ << 1);
        q[0] = nx;
        q[1] = ny;
      }
    }
    n = tail;
    for (i = 0; i < n; ++i) { // the marks off again
      q = PngAt(PNG_QUEUE, i << 1);
      x = q[0];
      y = q[1];
      *PngAt(PNG_ATTR, PngCellIndex(x, y)) &= 0x7F;
      if (pass) Stamp(x, y, i != 0);
    }
    if (n >= PNG_UNDOS) {
      Say(S_PNG_FILL_BIG);
      return;
    }
  }
}

// A's tool at the cursor
static void Use(void) {
  unsigned char i, *p;
  if (s.tool == PNG_PICKER) {
    PngCell(s.x, s.y, pixels, 0);
    p = PngAt(PNG_CLIP, 0);
    for (i = 0; i < 64; ++i, p += 2) {
      p[0] = (unsigned char)pixels[i];
      p[1] = pixels[i] >> 8;
    }
    s.clipped = 1;
    s.tool = PNG_PENCIL;
    Say(S_PNG_COPY_CELL);
    return;
  }
  if (!s.clipped) {
    if (s.tool == PNG_PENCIL) zoom = 1; // nothing to stamp: the cell's pixels
    else Say(S_PNG_NO_CELL);
    return;
  }
  if (s.tool == PNG_FILL) Fill();
  else {
    Stamp(s.x, s.y, stroke);
    stroke = 1;
  }
  Footer();
}

// the camera's goal on one axis: cell c centred, within 0 to max (an image smaller than the view: its place)
static int Goal(unsigned char c, unsigned int max, unsigned char half) {
  int g;
  if ((int)max <= 0) return (int)max;
  g = ((int)c << 3) + 4 - half;
  return g < 0 ? 0 : g > (int)max ? (int)max : g;
}

static int Glide(int at, int goal) { // a quarter of the way there, at least a pixel
  int d = goal - at;
  return at + (d > 0 ? (d + 3) >> 2 : -((3 - d) >> 2));
}

static void Cursor(void) { // the cursor sprite on its cell, hidden off the view (the camera still on its way)
  int y = ((int)s.y << 3) - s.cam_y + 8;
  SPRITE[1] = (unsigned char)(((int)s.x << 3) - s.cam_x + 8);
  SPRITE[2] = CURSOR_TILE;
  SPRITE[3] = gbc ? 8 : 0; // (GBC: its tile in bank 1)
  SPRITE[0] = y < 8 || y > (int)view_rows << 3 ? 0 : (unsigned char)(y + 16);
}

// the GB's: until Start (VIEW_MENU), or something for PNGTOOL.MOD or PNGEDIT.MOD (MAP_RUN)
static unsigned char Edit(void) {
  const unsigned char* buttons = (const unsigned char*)ModDriver(0x44);
  unsigned char key, step;
  while (1) {
    s.cam_x = Glide(s.cam_x, Goal(s.x, max_x, 80));
    s.cam_y = Glide(s.cam_y, Goal(s.y, max_y, view_rows << 2));
    ShowScroll(1);
    Cursor();
    if (zoom) {
      s.view = PNG_PIXEL_TOOLS;
      return PngView();
    }
    key = ModKey();
    if (!key) continue;
    if (key == KEY_MENU) return VIEW_MENU;
    s.request = key == KEY_UNDO ? PNG_ASK_UNDO : key == KEY_REDO ? PNG_ASK_REDO : key == KEY_INFO ? PNG_ASK_PANEL : 0;
    if (s.request) {
      m->run = s.request == PNG_ASK_PANEL ? MAP_PNG_TOOL : MAP_PNG_DO; // (s.panel 0: the view after)
      return MAP_RUN;
    }
    if (key == KEY_ENTER) {
      stroke = 0; // (A's press starts a stroke)
      Use();
      continue;
    }
    step = *buttons & PADF_B ? 4 : 1;
    if (key == KEY_LEFT) s.x = s.x < step ? 0 : s.x - step;
    else if (key == KEY_RIGHT) s.x = s.x + step >= s.cols ? s.cols - 1 : s.x + step;
    else if (key == KEY_UP) s.y = s.y < step ? 0 : s.y - step;
    else if (key == KEY_DOWN) s.y = s.y + step >= s.rows ? s.rows - 1 : s.y + step;
    else continue;
    if ((*buttons & PADF_A) && s.tool == PNG_PENCIL && s.clipped) Use(); // a stroke
  }
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char result;
  unsigned int id;
  PngBegin(context);
  if (s.error) { // PNGLOAD.MOD's: closes the editor, but for a GIF's frame (the image still open)
    id = s.error;
    s.error = 0;
    PngKeep();
    Report(id);
    if (s.magic != PNG_MAGIC) return 0;
  }
  if ((result = PngDispatch())) {
    PngKeep();
    return result;
  }
  ShowBegin();
  s.view = PNG_CELL_TOOLS;
  zoom = 0;
  view_rows = (unsigned char)ModStat(MODULE_STAT_ROWS);
  Range((unsigned int)s.cols << 3, 160, &s.cam_x, &max_x);
  Range((unsigned int)s.rows << 3, (unsigned int)view_rows << 3, &s.cam_y, &max_y);
  ModHideBox(); // (the host's loading box)
  if (sgb) { // PNGSGB.MOD's
    PngKeep();
    m->run = MAP_PNG_SGB;
    return MAP_RUN;
  }
  Show();
  Footer();
  result = Edit();
  SPRITE[0] = 0;
  if (result == VIEW_MENU) m->run = MAP_PNG_VIEW; // (the view again after the menu)
  PngKeep();
  return result;
}
