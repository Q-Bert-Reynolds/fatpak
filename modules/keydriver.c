// Driver setup is a small module: only the selected payload occupies page 15.
#include "../build/modules/sdk.h"
#include "lib/psram.h"
#include "lib/text.h"
#include "../src/ui/icons.h"

#define DRIVER_SIZE 0x8C0 // src/keyboard/keyboard.asm's KB_DRIVER_SIZE
#define DRIVER_BLOCKS 5 // its 512-byte blocks (ModDriver(block) installs one)
#define STAGE MODULE_STAGE
static const char ps2[] = "/GBCSYS/DRIVERS/PS2.DRV";
static const char snes[] = "/GBCSYS/DRIVERS/SGBMOUSE.DRV";
static const char igkb[] = "/GBCSYS/DRIVERS/IGKB.DRV";
static const char sgb_igkb[] = "/GBCSYS/DRIVERS/SGBIGKB.DRV";
static const char igkb2[] = "/GBCSYS/DRIVERS/IGKB2.DRV";
static const char sgb_igkb2[] = "/GBCSYS/DRIVERS/SGBIGKB2.DRV";
#define DRIVERS 4 // the menu's: NONE, PS/2, iGKBv1, iGKBv2 (then TEST)
static const unsigned char choices[9] = {0, 1, 2, 2, 1, 0, 2, 3, 3}; // the menu's choice of each type saved
static const unsigned char types[DRIVERS] = {0, 1, 2, 7}; // the type of each choice
static const unsigned char sgb_types[DRIVERS] = {5, 4, 6, 8}; // an SGB's: the SNES mouse with it
#define SGB_TYPE(type) ((type) >= 4 && (type) != 7) // the SNES mouse's: the BIOS bridge's packets after the slot

static unsigned char bridge; // Load uploaded the BIOS bridge

static unsigned char Load(unsigned char type) {
  ModuleLoad load;
  unsigned int expected, n, i;
  unsigned char block, header[17], count, hi = 0xFF, lo = 0xFF, x;
  const unsigned char* at;
  load.block = STAGE; load.blocks = 8;
  if (ModLoad(type == 1 ? ps2 : type == 4 || type == 5 ? snes : type == 6 ? sgb_igkb : type == 7 ? igkb2 :
              type == 8 ? sgb_igkb2 : igkb, &load)) return 1;
  Window(STAGE);
  for (i = 0; i < sizeof(header); ++i) header[i] = WINDOW[i];
  if (header[0] != 'F' || header[1] != 'P' || header[2] != 'K' || header[3] != 'D' || header[4] != 1 ||
      header[5] != (type == 5 ? 4 : type) || header[14] != *(volatile unsigned char*)0x14E ||
      header[15] != *(volatile unsigned char*)0x14F || *(unsigned int*)(header+6) != ModDriver(0x40) ||
      *(unsigned int*)(header+8) != ModDriver(0x41) || *(unsigned int*)(header+12) != DRIVER_SIZE) return 1;
  count = SGB_TYPE(type) ? header[16] : 0;
  if (SGB_TYPE(type) ? (!count || count > 64 || load.size != 512 + DRIVER_BLOCKS * 512 + (unsigned int)count * 16) : load.size != 512 + DRIVER_SIZE) return 1;
  expected = *(unsigned int*)(header+10);
  for (block = 0; (unsigned int)block * 512 < load.size - 512; ++block) {
    Window(STAGE + 1 + block);
    n = load.size - 512 - (unsigned int)block * 512;
    if (n > 512) n = 512;
    for (at = WINDOW; n; --n) { // CRC-16/CCITT a byte at a time, in 8-bit steps: a bit at a time took 3 s of boot
      x = hi ^ *at++;
      x ^= x >> 4;
      hi = lo ^ (unsigned char)(x << 4) ^ (x >> 3);
      lo = (unsigned char)(x << 5) ^ x;
    }
  }
  if (((unsigned int)hi << 8 | lo) != expected) return 1; // reject before replacing any active driver byte
  ModDriver(0x80); // stop the current keyboard before its code is replaced
  for (block = 0; block < DRIVER_BLOCKS; ++block) {
    Window(STAGE + 1 + block);
    ModDriver(block);
  }
  // the BIOS bridge's upload: not in fullscreen, where the kernel reads the mouse (EXIT's KeyboardSetup sends it)
  if (*(unsigned char*)ModDriver(0x43) & 4) count = 0;
  for (block = 0; block < count; ++block) {
    Window(STAGE + 1 + DRIVER_BLOCKS + (block >> 5));
    n = (unsigned int)(block & 31) * 16;
    for (i = 0; i < 16; ++i) WINDOW[i] = WINDOW[n + i];
    ModDriver(0x42);
  }
  bridge = count;
  return 0;
}
// SETTINGS > DRIVERS: NONE, PS/2 KEYBOARD, iGKBv1, iGKBv2, TEST. On an SGB each comes with the SNES mouse in port 2
// (SGBMOUSE.DRV: type 4 with PS/2, 5 without a keyboard; SGBIGKB.DRV: 6 with iGKBv1; SGBIGKB2.DRV: 8 with iGKBv2;
// fullscreen too, where the kernel reads the mouse); elsewhere a saved SGB type is its keyboard's. Without a menu (boot, EXIT) it loads the
// saved choice
unsigned char KeyboardDriverMenu(void* menu) {
  unsigned char type = *((unsigned char*)ModDriver(0x40) + 1), key, i;
  char lines[(DRIVERS + 1) * BOX_STRIDE];
  unsigned char has_sgb = *(unsigned char*)ModDriver(0x43) & 1;
  type = type < sizeof(choices) ? choices[type] : 1; // (3, the former mouse-only choice: iGKBv1)
  if (menu) { // the driver in use marked ▶ (src/app/dialogs.c's Choose)
    for (i = 0; i <= DRIVERS; ++i) {
      lines[i * BOX_STRIDE] = i == type ? MARK_RIGHT : ' ';
      lines[i * BOX_STRIDE + 1] = ' ';
      ModString(lines + i * BOX_STRIDE + 2, i == DRIVERS ? S_SUB_KEYBOARD_TEST : S_DRIVER_NONE + i);
    }
    while (1) {
      ModMenu(lines, DRIVERS + 1, type);
      while (!(key = ModKey()));
      if (key == KEY_ESCAPE || key == KEY_MENU || key == KEY_BACKSPACE) { ModHideBox(); return 0; }
      if (key == KEY_UP) type = type ? type - 1 : DRIVERS;
      if (key == KEY_DOWN) type = type < DRIVERS ? type + 1 : 0;
      if (key == KEY_ENTER) break;
    }
    if (type == DRIVERS) { ModHideBox(); return 2; }
  }
  type = (has_sgb ? sgb_types : types)[type];
  if (type && Load(type)) {
    // boot, EXIT: without the SGB's file its keyboard alone (PS/2's is built in)
    if (!menu && SGB_TYPE(type)) { type = types[choices[type]]; if (type == 1 || (type && Load(type))) return 0; }
    else { ModBox(Str(S_MODULE_DAMAGED)); while (!ModKey()); ModHideBox(); return 1; }
  }
  ModDriver((menu ? 0xC0 : 0x80) | type); // (its init stops a running bridge: flagged after it)
  if (type >= 4 && bridge) *(unsigned char*)ModDriver(0x43) |= 8; // SYS_INFO_BRIDGE: KBDriverStop stops it
  ModHideBox();
  return 0;
}
