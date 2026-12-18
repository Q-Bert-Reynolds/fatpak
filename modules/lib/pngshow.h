#ifndef FATPAK_MODULE_PNGSHOW_H
#define FATPAK_MODULE_PNGSHOW_H
// The PNG editor's cell view on the BG map (ModBackground, as TMAPVIEW's): PNGVIEW.MOD draws it, PNGTOOL.MOD's
// panel goes over it. The cells' tiles at their numbers ($8800 mode; GBC: 0-127 in VRAM bank 1, the host's text
// using bank 0's $9000), the image at the BG map's top left, the rest a dotted backdrop (GBC: tile 128 in bank 1;
// DMG: tile 255, or 0 when the image has all 256). GBC: the image's palettes; DMG and SGB at 160x144: greys.
#include "pngdoc.h"

#define SYS_INFO_SGBFS 4 // ModDriver(0x43)'s sys_info: the fullscreen terminal
#ifdef HOST_TEST
extern unsigned char host_vbk, host_bgp;
#define VBK host_vbk
#define BGP host_bgp
extern unsigned char host_sprite[4];
#define SPRITE host_sprite
#else
#define SPRITE ((unsigned char*)(OAM_BUFFER + MODULE_SPRITE * 4)) // y, x, tile, attributes
#define VBK (*(volatile unsigned char*)0xFF4F)
#define BGP (*(volatile unsigned char*)0xFF47)
#endif
#define BG_MAP ((unsigned char*)0x9800)
#define PANEL_MAP ((unsigned char*)0x9C00) // the panel's rows (ModBackground mode 5), its tiles at $8000
#define PANEL_TILE 42 // the panel's tiles from 42 ($8000 mode: DMG past the bars' 2-41; GBC bank 1), 20 a row
#define PANEL_LINE (PANEL_TILE + 80) // the separator's one tile
#define CURSOR_TILE 127 // the cursor sprite's (GBC bank 1)

extern unsigned char gbc, sgb;

void ShowBegin(void); // gbc and sgb
unsigned int ShowCell(int x, int y); // the image's cell x, y (past it: the backdrop) as tile << 8 | GBC attributes
void ShowPut(unsigned char x, unsigned char y); // the BG map's cell
void ShowCells(void); // the BG map's 32x32 cells
void ShowTile(unsigned int t); // tile t to VRAM
void Show(void); // everything: the tiles, the cursor's, the colours, the cells
unsigned char ShowScroll(unsigned char mode); // ModBackground at the camera (mode 1, 5 with the panel); the buttons held
void VPut(unsigned char* to, unsigned char value); // a byte to VRAM outside mode 3
void VTile(unsigned char* to, const unsigned char* from); // 16 bytes
#endif
