#ifndef FATPAK_APP_DIALOGS_H
#define FATPAK_APP_DIALOGS_H

#define BACK           0xFE // Choose: B or backspace, CANCEL is start or escape
#define CANCEL         0xFF
#define CHOOSE_RIGHT   0x40 // Choose's count | one of these: an option menu, selected (the current one) marked
#define CHOOSE_UP      0x80 // ▶, ▲ or ▼ (src/ui/icons.h)
#define CHOOSE_DOWN    0xC0

// a menu of count strings from first (S_* ids, consecutive in data/strings/strings.csv), under title if it isn't 0;
// count | CHOOSE_* marks the selected one
unsigned char Choose(const char* title, unsigned int first, unsigned char count, unsigned char selected);
void ShowMessage(const char* text);
void ShowBox(const char* text);
void ShowError(unsigned char result, unsigned int denied); // an FRESULT's message, string denied for FR_DENIED

#endif
