#ifndef FATPAK_UI_ICONS_H
#define FATPAK_UI_ICONS_H

// Button glyphs from ui_font.png, matching <BTN_*> in charmap.asm (scripts/fonts.py's BUTTON_ICONS).
// Octal escapes keep following letters from extending a character code.
#define ICON_A      "\001"
#define ICON_B      "\002"
#define ICON_SELECT "\003"
#define ICON_START  "\004"
#define ICON_RIGHT  "\021"
#define ICON_LEFT   "\022"
#define ICON_UP     "\023"
#define ICON_DOWN   "\024"
#define ICON_LR     "\025"
#define ICON_UD     "\026"
#define ICON_DPAD   "\027"
// A menu's current option (src/app/dialogs.c's Choose): ▶, or ▲ ▼ for a sort's direction, then a space; the
// other lines start with two spaces. The marks are a space wide in the VWF and drawn over the space after them
// (scripts/fonts.py), so the text lines up in every font.
#define MARK_RIGHT  29
#define MARK_DOWN   30
#define MARK_UP     31

#endif
