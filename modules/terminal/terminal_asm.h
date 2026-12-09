// The asm/cc adapter's state block, shared by its parser (TERMTOOL's history
// page) and its runner (termasm.c). Only PSRAM crosses pages.
#ifndef FATPAK_TERMINAL_ASM_H
#define FATPAK_TERMINAL_ASM_H
// Shared viewer scratch, below the assembler image and outside its source at
// $0200-$027f. No viewer runs concurrently with a foreground terminal command.
#define ASM_COMMAND_BLOCK 0x03FF
#define ASM_COMMAND_SOURCE 0x0200
#define A_VALID 0
#define A_STAGE 1
#define A_BACKUP 2
#define A_MODE 3 // 0 asm, CC_ROM or CC_ASM (cc -S)
#define A_PASS 4 // the CC pass last requested: each must name a later one
#define A_SOURCE 8
#define A_ARGOUT 49
#define A_PATH 90
#define A_OUTPUT 218
#define A_ARGC 346
#define A_BYTES 347
#define A_WORDS 348
#define A_INV 390
#define CC_ROM 1
#define CC_ASM 2
static unsigned char AsmGet(unsigned int at) { Window(ASM_COMMAND_BLOCK); return WINDOW[at]; }
static void AsmSet(unsigned int at, unsigned char n) { Window(ASM_COMMAND_BLOCK); WINDOW[at] = n; }
static void AsmText(unsigned int at, char* text, unsigned char load) {
  unsigned char i;
  Window(ASM_COMMAND_BLOCK);
  for (i = 0; i < PATH_SIZE; ++i) {
    if (load) text[i] = WINDOW[at + i]; else WINDOW[at + i] = text[i];
    if (!text[i]) return;
  }
  if (load) text[PATH_SIZE - 1] = 0;
}
// cc's unit name (its CcContext name and source), after the AsmContext in the
// borrowed clipboard: CCC fills in only the AsmContext.
#define CC_NAME ((char*)c->clipboard + sizeof(AsmContext))
typedef char cc_name_fits[sizeof(AsmContext) + FS_NAME_SIZE <= PATH_SIZE + FS_NAME_SIZE ? 1 : -1];
#endif
