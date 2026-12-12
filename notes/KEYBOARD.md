# Keyboard and mouse drivers

SETTINGS > DRIVERS in the editor or browser selects NONE, PS/2 KEYBOARD, iGKBv1 or
iGKBv2. On SGB, each choice also enables the SNES mouse in port 2. The selection takes
effect immediately and is saved with settings. Small documents also save it to
`EDITOR.SWP`; large documents keep it in PSRAM.

PS/2 is built in and is the default. Switching back after loading another driver
requires `PS2.DRV`. TEST diagnoses the selected driver without changing it: PS/2 shows
bits/errors; iGKB shows raw received bytes, four per row with ring indices. A pauses the
display while reception continues; B or Start returns. Display rows do not indicate
packet boundaries.

## iGKBv1

`IGKB.DRV` supports the insideGadgets USB adapter's original v1.0 firmware exactly as
shipped. `IGKBHandleCode` in `src/keyboard/igkb_handlers.asm` decodes HID usage + 93, or

+ 61 with Shift. Letters arrive as ASCII; digits, punctuation, function and navigation
keys use a separate table. The firmware loses modifier information and gives some
shifted non-letter keys ambiguous encodings. PS/2 or iGKBv2 is needed for full modifier
shortcuts.

The firmware reference is `sendHidPollMSG` in `CH559sdccUSBHost-master/uart.c` from the
[manufacturer's firmware and
demo](https://insidegadgets.com/files/insideGadgets_USB_Keyboard_v1.0.zip).

**USB mouse decoding is not enabled for iGKBv1.** FatPak did not adopt [bbbbbr's
modified mouse firmware](https://github.com/bbbbbr/gameboy-usb-mouse): v1 was kept
compatible with the original firmware. USB mouse support instead uses the raw HID
firmware and iGKBv2 driver below. The internal legacy type 3 still decodes experimental
three-byte mouse reports for UI regression tests; it is not a menu option or evidence of
the original adapter's mouse format. A saved type-3 selection migrates to iGKBv1.

## Mouse controls

The shared mouse handlers support these actions:

- Browser: left click selects; a second click on the same row within 400 ms opens it.
  Right click selects and opens the menu. Hover leaves selection alone.
- Editor: left click places the cursor; drag selects; Shift+click/drag extends from the
  cursor. Alt+click adds a caret; Alt+drag adds a selection; Alt+Shift+drag selects
  columns ([MULTISELECT.md](MULTISELECT.md)).
- Menus: hover highlights, left click chooses, and clicking outside closes.
- Scrollbar: drag the thumb or click the track, then release to move the view. The
  editor, browser and HEXVIEW claim it while waiting for input; other screens hide it.
  It appears only while the pointer is visible and there is content to scroll.

At 160×144 the pointer uses tile 16 of `img/ui_font.png`, copied to VRAM bank-0 tile

122. It is separate from the text cursor and OSK highlight, and hides after two seconds
without activity. Fullscreen SGB draws its own pointer and scrollbar in SNES OAM; see
[SGB.md](SGB.md#snes-mouse-in-fullscreen).

## iGKBv2

`IGKB2.DRV` uses the raw HID event firmware in `~/Projects/insideGadgetsUSB`.
`src/keyboard/driver_igkb2.asm` decodes its events; `SGBIGKB2.DRV` combines it with the
SNES mouse.

| Event | Encoding |
| --- | --- |
| Key press/release | HID usage / `F0 <usage>` |
| Modifiers | Usages `E0`–`E7`, with releases as above |
| Mouse motion, wheel, pan | `E8 <dx> <dy>`, `E9 <wheel>`, `EA <pan>` |
| Mouse buttons | `EB`–`EF`, with releases |
| Gamepad buttons | `A5`–`AF`, `F1`–`F4`, `F9` |
| Sticks, triggers | `F5`/`F6 <x> <y>`, `F7`/`F8 <value>` |
| Gamepad player | `FA`–`FD` selects the player for subsequent events |
| Extended state | `FE <code> ...`: touchpad, battery or pen state |

### Polling and recovery

`IGKB2Poll` in `src/keyboard/keyboard.asm` reads the link about every 2 ms from the
timer interrupt into the 64-byte scan-code ring. Frame-only polling can lose bytes
during redraws. It skips an unfinished transfer, then clocks the next; other drivers
stop the timer. Code that maps other banks masks it.

`00` is idle only between events; every payload value, including `00` and `FF`, is
valid. The poll retains a short run of zeroes after payload-bearing codes. The firmware
paces output to about 235 bytes/second; whole-event bursts can reach eight bytes, so the
bridge must accommodate them.

`FF` at an event boundary, an unknown extended code or ring overflow triggers
`IGKB2Lost`. It releases repeating keys, modifiers, chatpad layers, all players'
buttons/sticks and pointer state, while retaining locks. This avoids stuck input after
lost releases. An unplugged link reads `FF`.

### Decoded input

- Keys use usage tables and Shift punctuation. Left/right modifiers are tracked
  separately; Caps Lock toggles locally and Shift reverses it for letters. GUI/Super
  opens the menu. Outside typing mode, mapped keys act as pad buttons.
- The driver supplies repeat for characters and editing/navigation keys after
  `PAD_REPEAT_DELAY`, then every `PAD_REPEAT_RATE` frames. Escape, Insert, menu and
  function keys do not repeat.
- Mouse motion uses the 160×144 pointer and shared handlers. Buttons 1–3 are
  left/right/middle. Wheel notches become Up/Down keys, capped at three per event; pan
  is ignored. Fullscreen SGB uses the SNES mouse instead.
- Pen/eraser range state makes `E8` absolute tablet coordinates. The pointer scales x by
  5/8 and y by 9/16; tip-down holds left, and barrel buttons map to mouse buttons 2/3.
  Pressure, tilt and battery state are consumed but ignored.
- Touchpad finger 1 moves the pointer at half horizontal and quarter vertical scale,
  retaining fractional steps; a new touch starts without a jump. `F9` clicks left. The
  SGB variant skips touchpad data without moving a pointer.
- Gamepad east/south map to GB A/B; select, start, d-pad and the left stick also map to
  GB input. Each player's held state is separate, then combined, so one release cannot
  cancel another player's button.
- Chatpad Green/Orange select ASCII symbols from `IGKB2Chatpad`. Non-ASCII symbols fall
  back to the plain key (Orange+E gives e rather than é).

TEST displays raw bytes, including the zeroes retained by polling.

## Driver slot and packaging

The keyboard page (15) has a $8C0-byte slot at $A000 (`KB_DRIVER_SIZE`, shared by all
driver variants), with stable init and process jumps, installed in 512-byte blocks. Only
one driver payload occupies that slot. Common host setup, copying and settings code
stays outside it. Wide assembler modules can still borrow page 15 and restore the
selected payload afterwards.

`make assemble` builds `/GBCSYS/DRIVERS/{PS2,IGKB,IGKB2,SGBMOUSE,SGBIGKB,SGBIGKB2}.DRV`
along with the OS, KEYTEST.MOD, EDITOR.DAT and language files. Install them together.
Each driver has a 512-byte FPKD header followed by the slot payload. The header carries
its format version, driver kind, shared-state/init addresses, payload CRC-16/CCITT,
length and the OS ROM's global checksum. KEYTEST.MOD validates the complete staged image
before stopping or replacing the current driver. The final copy is 192 bytes, so it
cannot overwrite the host code after the slot.

Module ABI 11 adds ModDriver: commands 0–4 copy staging-window chunks; $40/$41 query the
shared-state/init addresses; $42 sends a staging-window SGB packet; $43 returns the
system-info address; $80–$88 initialize without saving; $C0 and up commit and save the
selected device (the type in bits 0–5). Calls switch pages through resident code. PS/2's
bit-level interrupt remains resident; USB devices use the GB's internal serial clock and
are polled by the loaded driver.

`tests/run_igkb.sh` exercises menus, typing (iGKBv1 and v2), raw capture, pause/resume,
driver swaps, cold-boot persistence and corrupt/foreign driver rejection on DMG and CGB.
It also retains the earlier mouse UI tests using explicit legacy type 3; those tests do
not validate the hardware's mouse wire format. Use `tests/run_igkb.sh mouse` for the
mouse UI and raw capture checks only, `tests/run_igkb.sh v2` for iGKBv2's (typing, Caps
Lock, repeat, modifiers, wheel, chatpad, extended codes, touchpad, pen, gamepad,
players, lost bytes, the mouse UI on DMG and SGB), `tests/run_igkb.sh pace` for v2 at
the hardware's pace: `GEARBOY_IGKB_BRIDGE=8` makes Gearboy send at the firmware's rate
into an 8-byte bridge that drops what doesn't fit (`GEARBOY_IGKB_TRACE=1` reports drops
and gaps between transfers), and fast typing with the mouse moving must lose nothing in
the editor or on TEST. Gearboy's `make -C tests igkb` checks queue behavior and both
firmwares' encoding.

## SNES mouse (Super Game Boy)

Connect a gamepad to SNES port 1 and the mouse to port 2. On an SGB every keyboard
choice comes with the mouse: PS/2 (the default) loads SGBMOUSE.DRV as type 4 (PS/2 and
the mouse), NONE loads it as type 5 (the mouse alone: PS/2 bytes are ignored), iGKBv1
loads SGBIGKB.DRV, type 6 (the iGKB and the mouse; without the file, at boot, IGKB.DRV
alone), and iGKBv2 SGBIGKB2.DRV, type 8 (without it, IGKB2.DRV alone). All three are the
mouse (in fullscreen the SNES kernel reads the mouse and the driver takes its events,
notes/SGB.md "SNES mouse in fullscreen"; at 160x144 the BIOS bridge below). Boot loads
it after the fullscreen takeover, so a fullscreen boot uploads no bridge; without the
file the built-in PS/2 driver stays. Elsewhere a saved 4, 5, 6 or 8 loads its keyboard
(PS/2, none, iGKBv1, iGKBv2). Every P1 read on an SGB at 160x144 first rotates the ICD2
back to controller 1 (`SGBInputSync`, reading the ID a few times after each select:
right after the write it can still read the last group's $F), with or without a bridge:
the bridge's upload starts four-controller mode before its driver is in, and the mouse's
bytes read as pad 1 then came out as Start and Select (the menu and the OSK opening).
The gamepad continues working. TEST shows the keyboard's bytes (the mouse's reports
aren't kept). At 160x144 coordinates cover the GB viewport (160 by 144 pixels). The
pointer remains hidden until motion or a button transition, then uses the same
browser/editor/menu handlers and two-second timeout as the experimental mouse path. In
the editor a click places the cursor, a drag selects, and Shift + a click (or drag)
selects from the cursor (the editor keeps the anchor at the cursor while nothing is
selected). Browser clicks select the target row directly; double-click and right-click
actions wait for that selection to be drawn.

The fullscreen kernel samples the mouse once per NMI frame. It sends motion and button
transitions through the input mailbox; the GB driver passes these to the shared mouse
handlers without uploading the BIOS bridge. Returning to 160×144 reloads the driver and
bridge. Fullscreen pointer and scrollbar details are in
[SGB.md](SGB.md#snes-mouse-in-fullscreen); the shared scrollbar code is
`src/ui/scrollbar.asm`.

`src/sgb/mouse.s` is assembled with cc65's ca65/ld65. SGBMOUSE.DRV includes both the GB
driver and CRC-covered DATA_SND packets uploading the SNES code to $001800. The BIOS's
$0800 command hook installs a private NMI handler and restores the hook's RTS. MASK_EN
freezes the SGB picture for the bulk upload and releases it after installation. During
uploads, acknowledgements and mailbox reads, the GB keeps its LCD STAT raster interrupts
enabled while masking VBlank, whose controller polling would otherwise interfere with
P1. The normal BIOS H/V IRQ display path remains active. The handler waits for automatic
controller polling, checks the port-2 mouse signature and clocks the remaining 16 motion
bits. It clamps the coordinates and publishes them through ICD2 controller bytes 2–4,
leaving controller 1 to the BIOS. The GB checks a commit byte before and after each
read, rejects a busy/inconsistent snapshot, and restores player 1 before returning.

Commit bit 0 means mouse present, bits 1/2 are left/right, bits 3–6 are an activity
counter, and bit 7 marks an update in progress. The SNES side queues motion and button
transitions; the counter advances when it publishes the next report. The GB acknowledges
each accepted report with a short DATA_SND write to $001FF0. Reports therefore survive a
busy GB without repeating clicks or refreshing the pointer timeout on idle polls. The
63-report FIFO coalesces motion within the same button state; if completely full, it
retains earlier edges and replaces its final report with the newest state so a release
is not lost during a long build. Switching drivers, rebooting, resetting the device or
launching a game disables the extra NMI and restores the BIOS vector and
single-controller mode. Failed game loads leave the bridge running. The stop only goes
out while a bridge runs (`SYS_INFO_BRIDGE`, sys_info bit 3: set after the upload,
cleared by the stop): it jumps into the bridge's code, which isn't there after
fullscreen's JUMP or EXIT. Leaving fullscreen for 160x144 loads the driver and its
bridge again; for a game it doesn't. The ACK waits 2 frames after an SGB attribute
packet (`SGBPacketAck`, [SGB.md](SGB.md#colours-at-160x144-2026-11-26)): the BIOS takes
a packet a frame, and a lost ACK would stop the reports.

`tests/run_snes_mouse.sh` runs a plain GB harness against the actual SGB1 BIOS and SNES
mouse emulation in Mesen. It exercises the production uploader and P1 reader with LCD
interrupts active, signed motion, buttons, clamping, pad 1, queued clicks while the GB
is busy, and uninstall. It requires `make assemble`, cc65, RGBDS, .NET and the sibling
MesenCE build. Override MESEN_DLL, SGB_BIOS and SGB_BOOT for other locations; defaults
use the files in Downloads. Firmware is copied only to a temporary test directory. The
harness is also built as `build/snes_mouse.gb`.

Gearboy's UI regression injects the three mailbox bytes into its controller ports
because that emulator has no SNES CPU; it checks the actual loaded GB driver and FatPak
UI separately, including the upload freeze, continued LCD raster updates, and direct
browser selection. It does not execute the SNES bridge. The real BIOS test currently
covers the supplied SGB1 ROM; physical SGB and SGB2 testing remain necessary.
