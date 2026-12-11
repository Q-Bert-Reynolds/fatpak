SetKeyboardMode::;a = mode
  ld b, a
  ld a, [kb_mode]
  cp a, b
  ret z
.clearFlags
  xor a
  ld [kb_flags], a
  ld [kb_button_state], a
  ld [kb_held_key], a
.setMode
  ld a, b
  ld [kb_mode], a
  ret

INCLUDE "src/keyboard/kb_handlers.asm"
