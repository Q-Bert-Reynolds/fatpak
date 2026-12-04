#ifndef FATPAK_INPUT_H
#define FATPAK_INPUT_H

#include "constants.h"

#include "pad.h"

unsigned char DpadRepeat(unsigned char pressed);
unsigned char MenuKey(void);

extern unsigned char pad_timer;
extern volatile unsigned char button_state;
extern volatile unsigned char last_button_state;
extern volatile unsigned char input_keys; // 1: the last input was the keyboard's (or mouse's), 0 the pad's (src/input.asm)
extern unsigned char PadPressed(void); // buttons pressed since the last call, latched in VBlank

#endif
