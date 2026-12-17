// Views of files the editor can't show: .tiles, .tile and .2bpp (2bpp Game Boy tiles, as img2rgbds.py writes
// them) in the tile editor, TILEVIEW.MOD with TILETOOL.MOD (modules/tiles.h: ViewModules; its menu has SAVE), .csv tables in CSVVIEW.MOD
// (modules/csvview.c, notes/SPREADSHEET.md), Beisbol .gbms metasprites in ANIMVIEW.MOD (modules/animview.c,
// notes/ANIMATION.md), Beisbol .tilemap images (with their .asm) in the tilemap editor, TMAPVIEW.MOD with TMAPTOOL.MOD (modules/lib/tmap.h),
// Beisbol .gbmap maps in MAPVIEW.MOD
// (modules/mapview.c), and binary files (a NUL in the first sector; text never has one) in
// HEXVIEW.MOD (modules/hexview.c). HEXVIEW reads the file through ModRead, TILEVIEW too past 112 KiB. MAPVIEW
// views a cache of the map assembled (ViewMap): the first time, or after the map changes, ASM.MOD and
// LINK.MOD build it from a wrapper the module writes, and it goes to /GBCSYS/CACHE.
#include <stddef.h>
#include "viewer.h"
#include "../input.h"
#include "paths.h"
#include "../app/dialogs.h"
#include "../editor/state.h"
#include "../editor/text_buffer.h"
#include "../editor/view.h"
#include "../fatfs/file_api.h"
#include "../fatfs/lib/ff.h"
#include "../modules/runtime.h"
#include "../ui/dialogs.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../ui/text.h"
#include "../ui/theme.h"
#include "../../modules/mapview.h"
#include "../../modules/view.h"
#include "../editor/build.h"
#include "../editor/document.h"
#include "../sgb/client.h"

extern unsigned char render_background, fs_map; // ModBackground's, on the GB or the SNES (still on: the map's on screen)

extern unsigned char buffer[512]; // FileViewRead's, and ViewMap's cache path
extern void SetWindowBlock(unsigned int block);
#define WINDOW ((const unsigned char*)0xBE00u)

#define KIND_HEX   0 // ViewKind
#define KIND_TILES 1
#define KIND_MAP   2
#define KIND_CSV   3
#define KIND_ANIM  4
#define KIND_TILEMAP 5

// KIND_TILES for a .tiles, .tile or .2bpp name, KIND_MAP for .gbmap, .png and .gif (MAPVIEW.MOD hands them to the PNG editor), KIND_CSV for .csv, KIND_ANIM for .gbms, KIND_TILEMAP for .tilemap, by the last
// extension, any case, else KIND_HEX. Each candidate ends in its kind (below 32), which the name's NUL
// (| $20: a space, which FAT names can't end in) reaches together with it; a 0 ends the list.
static unsigned char ViewKind(const char* name) __naked {
  name;
  __asm
	ld	h, d
	ld	l, e
	ld	bc, 0
.find:
	ld	a, [hl+]
	or	a, a
	jr	z, .found
	cp	a, 46
	jr	nz, .find
	ld	b, h
	ld	c, l
	jr	.find
.found:
	or	a, b
	ret	z
	ld	hl, .exts
.next:
	ld	d, b
	ld	e, c
.cmp:
	ld	a, [de]
	inc	de
	or	a, 32
	cp	a, [hl]
	inc	hl
	jr	z, .cmp ;// (the name's end, 32, never matches a letter)
	dec	hl
	cp	a, 32
	jr	nz, .skip
	ld	a, [hl]
	cp	a, 32
	ret	c ;// both ended: the kind
.skip:
	ld	a, [hl+]
	cp	a, 32
	jr	nc, .skip ;// past the candidate's kind
	ld	a, [hl]
	or	a, a
	jr	nz, .next
	ret ;// the list's end: KIND_HEX
.exts:
	db	"tiles", KIND_TILES, "tile", KIND_TILES, "2bpp", KIND_TILES, "gbmap", KIND_MAP, "csv", KIND_CSV, "gbms", KIND_ANIM, "tilemap", KIND_TILEMAP, "png", KIND_MAP, "gif", KIND_MAP, 0
  __endasm;
}

// a viewer module's path into to (here, not literals: bank 1 is full, page 15 nearly): /GBCSYS/MODULES/, the name,
// .MOD; returns its ID. which: a kind for its viewer (KIND_TILES, KIND_MAP, KIND_CSV, KIND_ANIM, KIND_TILEMAP), an
// editor's kind | 8 for its other module (TILETOOL, TMAPTOOL), or the map's MAP_LOAD, MAP_SAVER, MAP_IMAGE (modules/mapview.h)
static unsigned char ViewerPath(char* to, unsigned char which) __naked { // its module ID
  to; which;
  __asm
	ld	c, a
	ld	hl, .prefix
	call	.copy
	ld	a, c
	dec	a ;// (the table from kind 1)
	jr	z, .name
	ld	b, a
.skip:
	ld	a, [hl+]
	or	a, a
	jr	nz, .skip
	inc	hl ;// (its ID)
	dec	b
	jr	nz, .skip
.name:
	call	.copy
	ld	c, [hl]
	ld	hl, .suffix
	call	.copy
	ld	[de], a ;// (0)
	ld	a, c
	ret
.copy: ;// up to hl's 0 (hl past it, a 0), de at the end
	ld	a, [hl+]
	or	a, a
	ret	z
	ld	[de], a
	inc	de
	jr	.copy
.suffix:
	db	".MOD", 0
.prefix: ;// then each name and its ID, where the copy leaves hl
	db	"/GBCSYS/MODULES/", 0
	db	"TILEVIEW", 0, MODULE_TILEVIEW, "MAPVIEW", 0, MODULE_MAPVIEW, "CSVVIEW", 0, MODULE_CSVVIEW, "ANIMVIEW", 0, MODULE_ANIMVIEW ;// kinds 1-4
	db	"TMAPVIEW", 0, MODULE_TMAPVIEW, 0, 0, 0, 0, 0, 0 ;// 5-8
	db	"TILETOOL", 0, MODULE_TILETOOL, "MAPLOAD", 0, MODULE_MAPLOAD, "MAPSAVE", 0, MODULE_MAPSAVE ;// 1 | 8, MAP_LOAD, MAP_SAVER
	db	"MAPIMG", 0, MODULE_MAPIMG, "TMAPTOOL", 0, MODULE_TMAPTOOL ;// MAP_IMAGE, 5 | 8
  __endasm;
}

// a view's rows, cleared, with bars (a map hides them while it's shown: ModBackground) (page 10: FIXED is full)
static void ViewBegin(void) {
  unsigned char row, i;
  unsigned char* attrs = tile_attrs;
  BeginView(1);
  for (row = 0; row < tb_rows; ++row) {
    DrawRow(row, 0, "");
    tb_row_states[row] = 0; // no markdown heading fonts
    for (i = 0; i < screen_stride; ++i) *attrs++ = STYLE_TEXT << 4 | 4;
  }
}

// ModBackground(1 or 2)'s first call (ABI 13, src/ui/render.asm): the bars drawn again, the only rows
// EditorDraw draws meanwhile. DMG/SGB: the module has the $8800 tiles, the bars' blocks (8, 17) too, so
// they use blocks 0 and 1 ($8000 only), in window map rows 0 and 1, until BackgroundText
void BackgroundBars(void) {
  if (!render_gbc) {
    render_row_blocks[0] = 0;
    render_row_blocks[screen_rows - 1] = 1;
    map_blocks[BG_MAP_ROWS] = 0;
    map_blocks[BG_MAP_ROWS + 1] = 1;
    RenderSetMapRow(BG_MAP_ROWS, 0);
    RenderSetMapRow(BG_MAP_ROWS + 1, 1);
  }
  EditorRedraw();
}

// ModBackground(0): the text back after a module drew the BG map itself. Each BG and window map row
// points at its block again, every row is drawn again, and the theme's palettes
void BackgroundText(void) {
  unsigned char i;
  for (i = 0; i < BG_MAP_ROWS + WIN_MAP_ROWS; ++i) map_blocks[i] = 0xFF;
  Layout();
  EditorRedraw();
  ThemeApply();
}

// the cache's path MAPVIEW.MOD left at MAP_PATH_BLOCK into buffer (not the stack: ViewMap is deep
// in the browser's, and RunModule and FatFs need the rest), then its folders that aren't there yet
static void CacheFolders(void) {
  char* p = (char*)buffer;
  unsigned char i = 0;
  SetWindowBlock(MAP_PATH_BLOCK);
  while ((p[i] = WINDOW[i]) != 0 && ++i != 255);
  p[i] = 0;
  SetWindowBlock(TB_PSRAM_HIGH << 8);
  for (++p; *p; ++p) if (*p == '/') {
    *p = 0;
    f_mkdir((char*)buffer);
    *p = '/';
  }
}

// FILEINFO and viewers use this scratch row only while drawing/loading (their paths): off the browser's deep stack
extern char file_info_line[FS_NAME_SIZE];

// a map's module: run's (MAP_LOAD, MAP_SAVER, MAP_IMAGE; MAP_EDIT, MAP_TOOL, MAP_CHUNK, MAP_DOOR by their strings: page 7 is
// full), MAPVIEW.MOD if 0 (page 15, as ViewModules: ROM0 is full)
static unsigned char MapModule(unsigned char run) __naked {
  run;
  __asm
	cp	a, MAP_EDIT
	jr	c, .kind
	push	af
	add	a, LOW(S_MAPEDIT_PATH - MAP_EDIT) ;// (its string, S_MAPTOOL_PATH, S_MAPCHUNK_PATH, S_MAPDOOR_PATH next)
	ld	e, a
	ld	a, 0
	adc	a, HIGH(S_MAPEDIT_PATH - MAP_EDIT)
	ld	d, a
	call	_Str
	ld	d, b
	ld	e, c
	pop	af
	add	a, MODULE_MAPEDIT - MAP_EDIT
	jp	_RunModule
.kind:
	or	a, a
	jr	nz, .run
	ld	a, KIND_MAP
.run:
	ld	de, _file_info_line
	call	_ViewerPath
	ld	de, _file_info_line
	jp	_RunModule
  __endasm;
}

// MAPVIEW.MOD, with the map's folder as module_dir: when the module asks (a v1 map), ASM.MOD and LINK.MOD
// build its wrapper, the image goes to the cache's path, its folders made as needed, and the
// module runs again to show the map or what went wrong (until VIEW_MENU: ShowFileView's). Not while a
// large file is open: its add buffer is where the assembler works. MAP_RUN: the module m->run says next
// (a v2 map's MAPLOAD.MOD, MAPIMG.MOD, MAPSAVE.MOD), MAPVIEW.MOD if 0. m's dir and name set
static unsigned char ViewMap(MapContext* m) {
  unsigned char result;
  module_dir = m->dir;
  while (1) {
    module_context = m;
    if ((result = MapModule(m->run))) break;
    if (module_status == MAP_RUN) continue;
    if (module_status != MAP_BUILD) break;
    m->state = MAP_LARGE;
    if (doc_large) continue;
    ShowBusy(Str(S_ASSEMBLING));
    module_frames = 0;
    if (!(m->result = BuildModule(&m->build, BUILD_ASM)) && !module_status) m->result = BuildModule(&m->build, BUILD_LINK);
    if (!m->result && !(m->status = module_status)) {
      CacheFolders();
      m->result = FileWriteImage((char*)buffer, m->build.blocks);
    }
    HideBox();
    m->state = MAP_BUILT;
  }
  module_dir = 0;
  return result;
}

// a module viewer: CSVVIEW, ANIMVIEW, or an editor's two modules, TILEVIEW.MOD (TMAPVIEW.MOD) and TILETOOL.MOD
// (TMAPTOOL.MOD) for what it hands over (VIEW_TOOLS: its panel, undo) and the menu's choices that need it (FILE >
// SAVE, leaving with edits: request, leave), until either returns another result (modules/tiles.h, lib/tmap.h)
// (asm: SDCC's C for this loop didn't fit any page; it reads request and leave at these offsets)
typedef char map_editor_in_build[offsetof(MapContext, leave) < offsetof(MapContext, full) ? 1 : -1]; // (mapview.h's union)
typedef char view_request_at[offsetof(ViewContext, request) == 0x23 && offsetof(ViewContext, leave) == 0x24 ? 1 : -1];
static unsigned char ViewModules(ViewContext* v, unsigned char kind) __naked {
  v; kind;
  __asm
	push	de ;// v
	ld	c, a ;// kind
.again:
	pop	de
	push	de
	ld	hl, _module_context ;// (RunModule clears it)
	ld	[hl], e
	inc	hl
	ld	[hl], d
	ld	hl, 0x23 ;// request, then leave: either, the editor's other module (kind | 8)
	add	hl, de
	ld	a, [hl+]
	or	a, [hl]
	ld	a, c
	jr	z, .view
	or	a, 8
.view:
	push	bc
	ld	de, _file_info_line
	call	_ViewerPath
	ld	de, _file_info_line
	call	_RunModule
	pop	bc
	or	a, a
	jr	nz, .done
	ld	a, [_module_status]
	cp	a, VIEW_TOOLS
	jr	z, .again
	xor	a, a
.done:
	pop	de
	ret
  __endasm;
}

// Start in a viewer (VIEW_MENU): BrowserMenu (MENU_VIEWER, MENU_MAP), and the view again where it was;
// a map still on screen (only the menu's boxes covered it) isn't drawn again, the map's REBUILD builds it
unsigned char ShowFileView(char* path, const FileEntry* entry, unsigned char mode, BrowseContext* c) {
  ViewContext v;
  MapContext m;
  unsigned char result, kind = mode == VIEW_TILES ? KIND_TILES : mode == VIEW_SHEET ? KIND_CSV : mode ? KIND_HEX : ViewKind(entry->name),
    shown, action = 0;
  unsigned int n;
  char* slash = path;
  if (mode == VIEW_TEXT || FileViewOpen(path)) return 0; // opening it as text reports the error
  shown = view_size != 0 || kind == KIND_MAP; // an empty one opens as text, but a map (its template: MAPCHUNK.MOD's)
  if (!kind && !mode) {
    shown = 0;
    view_pos = 0;
    n = FileViewRead(512);
    while (n) if (!buffer[--n]) { shown = 1; break; }
  }
  if (shown) {
    v.size = view_size;
    v.top = v.cursor = 0;
    v.records = 0;
    v.dirty = v.request = v.leave = v.redraw = 0;
    v.hires = resolution == RESOLUTION_512;
    m.state = m.kept = m.run = m.dirty = 0; // (MAP_NEW; dirty read at every viewer's CLOSE)
    for (n = 0; path[n]; ++n) if (path[n] == '/') slash = path + n;
    while (1) {
      if (!m.kept) {
        font = kind == KIND_HEX || kind == KIND_CSV ? FONT_FIXED : FONT_VWF;
        SetFont(font);
        render_text = font == FONT_FIXED; // hex and csv: styled rows (dim bytes, separators, row numbers)
        ViewBegin();
        *ToLatin1(file_info_line, entry->name, FS_NAME_SIZE - 1) = 0;
        DrawRow(HEADER_LINE, 1, file_info_line);
      }
      module_context = &v;
      if (kind == KIND_MAP) {
        m.full = !bars_on;
        m.hires = resolution == RESOLUTION_512;
        *slash = 0; // the map's folder
        m.dir = path;
        m.name = slash + 1;
        result = ViewMap(&m);
        v.leave = m.leave; // (MAPTOOL.MOD's: the menu's choice to carry out, after its edits were saved or let go)
        *slash = '/';
      }
      else if (kind) { // its folder for ModLoad, which reads the file whole (TILEVIEW's, and to save it)
        *slash = 0;
        module_dir = path;
        v.name = slash + 1;
        v.dir = path;
        result = ViewModules(&v, kind);
        module_dir = 0;
        *slash = '/';
      }
      else result = RUN_MODULE(HEXVIEW);
      if (result) ShowModuleError(result);
      if (result || module_status != VIEW_MENU) {
        action = v.leave; // (the editor's edits saved or let go)
        break;
      }
      FileViewClose(); // (INFO reads it)
      *slash = 0;
      action = BrowserMenu(c, kind == KIND_MAP ? MENU_MAP : kind == KIND_TILES || kind == KIND_TILEMAP ? MENU_EDITOR : MENU_VIEWER);
      *slash = '/';
      PadPressed(); // (Escape latched a Start too: not the view's)
      m.state = MAP_RESUME;
      v.request = action == ACTION_SAVE ? VIEW_SAVE : 0;
      if (action == ACTION_REBUILD || action >= ACTION_SAVE) { // the map's (= MAP_REBUILD, MAP_SAVE...)
        m.state = action; // SAVE AS: its name (MAPVIEW.MOD left the map's)
        if (action == ACTION_SAVE_AS && !AskName(MAP_SAVE_NAME(&m), S_SAVE_AS)) m.state = MAP_RESUME;
        action = 0;
      }
      else if (action && (v.dirty | m.dirty)) { // the editor asks about its edits first
        v.leave = m.leave = action;
        action = 0;
      }
      if (action) break;
      m.kept = render_background | fs_map;
      action = 0;
      if (FileViewOpen(path)) break;
    }
    ModuleAPIBackground(0, 0); // (a map the menu left on)
    EditorRedraw(); // the modules' rows aren't text
  }
  FileViewClose();
  return action >= ACTION_OPEN && action < ACTION_CLOSE ? action : shown;
}
