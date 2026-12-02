#ifndef FATPAK_EDITOR_CARETS_H
#define FATPAK_EDITOR_CARETS_H

// multiple selections (carets.asm): Ctrl+D keeps the selection and adds the next instance
extern unsigned char carets; // the kept selections, while selecting (InCarets)
unsigned char InCarets(void); // the kept selections, 0 if they're gone
void CaretHighlight(void); // the caret sprites hidden, then the kept selections drawn
void CaretEdit(unsigned char key); // a key typed, KEY_BACKSPACE, KEY_DELETE, or 0: paste
unsigned char CaretCopy(void); // 0 if it doesn't fit
void CaretBlink(unsigned char show); // the caret sprites blink with the cursor

#endif
