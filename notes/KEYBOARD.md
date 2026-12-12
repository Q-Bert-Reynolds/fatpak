# Keyboard and mouse drivers

SETTINGS > DRIVERS is available in both the editor and browser. Select
NONE, PS/2 KEYBOARD, iGKBv1 or iGKBv2; on an SGB each comes with the SNES mouse (below). TEST opens the packet diagnostic screen.
iGKBv1 is the insideGadgets USB adapter with its original firmware (mouse packet decoding awaits hardware capture);
iGKBv2 is the same adapter with the raw HID event firmware (below, "iGKBv2"). A saved mouse-only selection (3)
loads this same driver. The selection takes effect immediately and is stored with the settings (SET6, with SET2–SET5 migration).
Small documents also save the setting to EDITOR.SWP before the menu returns.
A large document keeps it in PSRAM, like the existing theme setting.

PS/2 is the default, built into the OS. Switching back to it after another
driver loads PS2.DRV. TEST keeps the selected driver and shows its
received bytes; it does not force PS/2 mode.

In Gearboy, select Input > PS/2 Keyboard, iGKB USB Keyboard / Mouse (v1) or iGKB v2 USB Keyboard / Mouse.
These devices are mutually exclusive and yield the serial port to a connected link cable. Caps Lock routes host keyboard
keys into the selected keyboard, as for the existing PS/2 support. Mouse
movement and left/right buttons are sent only over the displayed viewport;
leaving it releases held buttons. Movement is scaled to emulated pixels,
including SGB output, and pending hover motion is coalesced.

The SNES mouse and retained experimental mouse path use tile 26 of `img/ui_font.png` for its mouse pointer, separate from
both the insertion cursor and the on-screen keyboard. It appears on the first
complete mouse report and hides after two seconds without input. Its tile is
copied into the unused VRAM bank-0 tile 122, outside the text renderer's blocks.

One left click in the browser selects a row; a second left click on that row
within 400 ms opens its file or folder. Right click selects the row and opens
the menu. Hovering alone leaves the browser selection unchanged. In the editor,
left click positions the cursor, dragging selects text from that click, and
right click opens the menu. Menu hover highlights an item, left click performs
it, and clicking outside closes the menu. Title lines are excluded from menu
hit testing. Navigation waits for each queued event to be consumed before
confirming an action, including clicks several rows from the current selection.
Mouse reports are processed in bursts of three bytes so a complete report can
be handled in one frame.

PS/2 decoding (`src/keyboard/ps2_handlers.asm`): every byte's handler returns through the code that clears the
E0/F0 flags, those the extended checks jump to directly too. The keyboard's fake Shift codes around the grey keys
(E0 12 and E0 59, with E0 F0 before them while Shift or Num Lock is on) and Print Screen, Menu and the locks do
nothing. Before, E0 12 left the extended flag set, so the next F0 12 (the left Shift let go) read as Print
Screen and Shift stayed down; the right Shift's 59 took another path, which is why only the left one stuck.

## iGKBv2

The raw HID event firmware (`~/Projects/insideGadgetsUSB`, its README's "Wire behavior" and `protocol/`):
a key press is its HID usage, `F0 <usage>` its release, the modifiers are keys (`E0`–`E7`), `E8 <dx> <dy>` is
mouse motion, `E9 <wheel>`, `EB`–`EF` mouse buttons, `A5`–`AF`, `F1`–`F4` gamepad buttons, `F5`/`F6 <x> <y>`
sticks, `F7`/`F8` triggers, `FA`–`FD` the player and `FE` an extended code (touchpad fingers, battery, pen
state, pressure and tilt). `src/keyboard/driver_igkb2.asm` (IGKB2.DRV, type 7;
SGBIGKB2.DRV, type 8, with the SNES mouse) decodes it:

- **Reading the link** (`IGKB2Poll`, `src/keyboard/keyboard.asm`): the firmware sends up to 235 bytes a second
  and the adapter's AVR bridge holds only a few for the GB, so the link is read from the timer interrupt, not the
  main loop. Read once a pass of the main loop (as v1 is), any pass longer than a frame or two (TEST's redraws,
  the editor's) lost bytes: dropped keys, and lost releases left keys repeating. The timer (started by
  `IGKB2Reset`, every 8 ticks of 4096 Hz, 16 on a CGB in double speed) fires about every 2 ms, like
  `linktest.gb`'s 3 ms, which loses nothing: the poll takes the last transfer's byte, clocks the next and puts the
  byte in `kb_scan_code_buffer` (the 64-byte capture ring TEST shows), and the driver decodes from
  `kb_buffer_read` each frame. Each transfer takes 1 ms, so the bridge has time to load its next byte (a
  back-to-back read may not give it that). A poll that comes while a transfer still runs (soon after one held
  back by code with interrupts off) does nothing. The handler is in ROM0 (the vector, `IGKB2PollOff`) and bank 1,
  with its state in HRAM (`igkb_keep`, `igkb_lost`): sections that map other banks mask the timer. Under another
  driver it stops the timer. The SGB's driver variant fills its slot exactly.
- **Idle and payload bytes**: `00` is the link's idle byte only between events; inside one (after a prefix)
  every byte is data, `00` and `FF` too. The poll keeps `00`s only within 3 bytes after any byte of `E8` and up
  (every code with a payload is one; a payload byte there only keeps a few more `00`s, which the decoder skips).
  The firmware paces itself to about 4 bytes a frame, merging motion and other values while they wait. Its
  allowance saved while idle is 4 bytes (`LINK_BURST_BYTES`), but an event always goes out whole, overdrawing
  it, so the largest burst is 8: three one-byte events, then a player code and `FE 01 <x> <y>`, followed by a
  pause while the debt is paid; the bridge must hold that many.
- **Lost bytes**: `FF` where a code starts, or an unknown extended code, is never sent, so either means a byte
  was lost, maybe a release. So does a full ring (`igkb_lost`: the main loop took more than about 190 ms to
  come back while bytes streamed in). `IGKB2Lost` lets go of everything held: the repeating key, the modifiers
  (not the locks), the chatpad's layers, every player's buttons and stick, the mouse buttons, the pen and the
  touchpad finger. An unplugged link reads `FF`, a lost byte each poll.
- **Keys**: a table from usage to character or `KEY_*` (`IGKB2Keys`, `IGKB2Shifted` for Shift's punctuation).
  The left and right modifiers are held separately (`igkb2_mods`), so letting go of one leaves the other's.
  Caps Lock is the GB's (the firmware sends the key): it toggles `KB_MOD_CAPS_LOCK`, which Shift reverses on
  letters. GUI is Super, a `KEY_MENU` when pressed, as PS/2's. Outside the editor keys are the pad's
  buttons as PS/2's are, releases included.
- **Repeat**: the firmware sends no repeats, so a held character, Backspace, Tab, Enter, Delete, arrow, Home,
  End or Page key repeats after `PAD_REPEAT_DELAY` every `PAD_REPEAT_RATE` frames, while the editor has taken
  the last one (not Escape, Insert, the menu or function keys). Its release stops it.
- **Mouse**: relative motion moves the pointer over the GB's 160x144 (in the SGB's fullscreen, where the
  kernel draws the SNES mouse's pointer, the adapter's mouse is ignored); buttons 1–3 are left, right and
  middle, and go through the same `IGKBMouseReport` as the other mice. The wheel is Up or Down, a key a notch
  (3 at most an event). Pan is ignored.
- **Extended codes** (`FE`, then the code, or `F0` and the code): each code's payload is skipped by its
  length (`FE 01`/`02`/`BA` two bytes, `C8`/`C9` one, `F0` one, `C0`–`C4` none); an unknown code is a lost
  byte (above). The battery, pen pressure and tilt and the second finger are ignored.
- **Pens** (`FE C0`–`C4`, the cursor state, `igkb2_cursor`): while a pen or eraser is in range `E8 <x> <y>`
  is where it is, 0–255 across the tablet, placing the pointer at x·5/8, y·9/16 of the 160x144; its tip down
  (`C2`, `C4`) holds the left button, hovering lets it go. Barrel buttons are mouse buttons 2 and 3.
- **Touchpads** (DualShock 4, DualSense): finger 1's motion moves the pointer, half of it across and a
  quarter down (the pads are about 2:1), odd steps kept for the next; a new touch starts a stroke without a
  jump. `F9`, the pad's click (or the Switch's capture), is the left button. SGBIGKB2.DRV leaves the touchpad
  pointer out (its slot is full; the SNES mouse is its pointer) but still skips the codes.
- **Gamepads**: by position (east is the GB's A, south B, as on Nintendo's pads), select, start, the d-pad and
  the left stick (half way out) are the GB's pad (`kb_button_state`). `FA`–`FD` name the player of the events
  after them; each player's buttons and stick are kept apart (`igkb2_pads`) and the pad is all of them
  together, so one player's release leaves another's button held. The rest is ignored.
- **Chatpad**: Green and Orange are held like modifiers; with one held a key types its symbol when it's ASCII
  (`IGKB2Chatpad`, from `protocol/chatpad_symbols.c`), else the plain key (Orange+E, é, types e).

TEST shows v2's bytes as it does v1's, four a row, with the `00`s the poll keeps.

## Wire formats

The keyboard follows the manufacturer's v1.0 CH559 firmware: HID usage + 93,
or + 61 with Shift. Letters therefore arrive as ASCII; digits, punctuation,
function and navigation keys are mapped separately. That firmware loses modifier
information and produces ambiguous bytes for some shifted non-letter keys;
the emulator preserves that encoding rather than inventing a different wire
format. PS/2 remains the option for complete modifier shortcuts.

Reference: [insideGadgets keyboard firmware and demo](https://insidegadgets.com/files/insideGadgets_USB_Keyboard_v1.0.zip),
`CH559sdccUSBHost-master/uart.c`, `sendHidPollMSG`.

The experimental mouse protocol follows [bbbbbr's modified mouse firmware/example](https://github.com/bbbbbr/gameboy-usb-mouse).
A report is three nonzero bytes:

| Byte | Meaning |
| --- | --- |
| 0 | $40, buttons in bits 0–2, positive X/Y in bits 4/5 |
| 1 | $80 plus absolute X movement (0–127) |
| 2 | $80 plus absolute Y movement (0–127) |

Zero is idle; $FF is valid movement magnitude 127. A new header restarts an
incomplete packet. Physical mouse use needs the modified firmware; it handles keyboard and mouse
USB device types together.

The actual hardware's combined keyboard/mouse wire format is still being
investigated. The unified option retains the established keyboard decoder;
automatic mouse decoding is deferred until raw hardware captures establish
its framing. The older experimental three-byte mouse decoder remains available
internally as legacy type 3, but is not a separate menu option. Gearboy can queue
both keyboard bytes and the experimental mouse reports into one adapter for
capture tests; that does not establish the physical adapter's mouse protocol.

TEST shows the most recent 44 nonzero iGKB serial bytes, four per row,
with their ring indices. These are raw display groups, not asserted packet
boundaries. `$FF` is retained. A pauses/resumes the display while reception
continues; B or Start returns. PS/2 keeps its bit/error view. The test module
never changes the selected driver.

## Driver slot and packaging

The keyboard page (15) has a $8C0-byte slot at $A000 (`KB_DRIVER_SIZE`, sized for the SGB's driver: PS/2 and
the SNES mouse), with stable init and process jumps, installed in 512-byte blocks. Only one driver payload occupies that slot. Common host setup,
copying and settings code stays outside it. Wide assembler modules can still
borrow page 15 and restore the selected payload afterwards.

`make assemble` builds `/GBCSYS/DRIVERS/{PS2,IGKB,IGKB2,SGBMOUSE,SGBIGKB,SGBIGKB2}.DRV` along with the OS,
KEYTEST.MOD, EDITOR.DAT and language files. Install them together. Each driver
has a 512-byte FPKD header followed by the slot payload. The header carries its
format version, driver kind, shared-state/init addresses, payload CRC-16/CCITT,
length and the OS ROM's global checksum. KEYTEST.MOD validates the complete
staged image before stopping or replacing the current driver. The final copy
is 336 bytes, so it cannot overwrite the host code after the slot.

Module ABI 11 adds ModDriver: commands 0–2 copy staging-window chunks; $40/$41
query the shared-state/init addresses; $42 sends a staging-window SGB packet; $43 returns the system-info address; $80–$84 initialize without saving;
$C0 up commit and save the selected device (the type in bits 0–5). Calls switch pages through resident
code. PS/2's bit-level interrupt remains resident; USB devices use the GB's
internal serial clock and are polled by the loaded driver.

`tests/run_igkb.sh` exercises menus, typing (iGKBv1 and v2), raw capture, pause/resume, driver
swaps, cold-boot persistence and corrupt/foreign driver rejection on DMG and
CGB. It also retains the earlier mouse UI tests using explicit legacy type 3;
those tests do not validate the hardware's mouse wire format. Use
`tests/run_igkb.sh mouse` for the mouse UI and raw capture checks only, `tests/run_igkb.sh v2` for iGKBv2's
(typing, Caps Lock, repeat, modifiers, wheel, chatpad, extended codes, touchpad, pen, gamepad, players, lost bytes, the mouse UI on DMG and SGB),
`tests/run_igkb.sh pace` for v2 at the hardware's pace: `GEARBOY_IGKB_BRIDGE=8` makes Gearboy send at the
firmware's rate into an 8-byte bridge that drops what doesn't fit (`GEARBOY_IGKB_TRACE=1` reports drops and
gaps between transfers), and fast typing with the mouse moving must lose nothing in the editor or on TEST.
Gearboy's `make -C tests igkb` checks queue behavior and both firmwares' encoding.

## SNES mouse (Super Game Boy)

Connect a gamepad to SNES port 1 and the mouse to port 2. On an SGB every keyboard choice comes with the mouse:
PS/2 (the default) loads SGBMOUSE.DRV as type 4 (PS/2 and the mouse), NONE loads it as type 5 (the mouse
alone: PS/2 bytes are ignored), iGKBv1 loads SGBIGKB.DRV, type 6 (the iGKB and the mouse; without the file, at
boot, IGKB.DRV alone), and iGKBv2 SGBIGKB2.DRV, type 8 (without it, IGKB2.DRV alone). All three are the mouse (in fullscreen the SNES
kernel reads the mouse and the driver takes its events, notes/SGB.md "SNES mouse in fullscreen"; at 160x144 the
BIOS bridge below). Boot loads it after the fullscreen takeover, so a fullscreen boot uploads no bridge; without
the file the built-in PS/2 driver stays. Elsewhere a saved 4, 5, 6 or 8 loads its keyboard (PS/2, none, iGKBv1, iGKBv2).
Every P1 read on an SGB at 160x144 first rotates the ICD2 back to controller 1 (`SGBInputSync`, reading
the ID a few times after each select: right after the write it can still read the last group's $F), with or
without a bridge: the bridge's upload starts four-controller mode before its driver is in, and the mouse's
bytes read as pad 1 then came out as Start and Select (the menu and the OSK opening). The gamepad continues working.
TEST shows the keyboard's bytes (the mouse's reports aren't kept). At 160x144 coordinates cover the GB
viewport (160 by 144 pixels).
The pointer remains hidden until motion or a button transition, then uses the
same browser/editor/menu handlers and two-second timeout as the experimental
mouse path. In the editor a click places the cursor, a drag selects, and Shift + a
click (or drag) selects from the cursor (the editor keeps the anchor at the cursor
while nothing is selected). Browser clicks select the target row directly; double-click and
right-click actions wait for that selection to be drawn.

While the pointer shows, the editor, the browser and HEXVIEW show a scroll bar at 160x144 (all models) and in
the SGB's fullscreen modes, unless everything is on screen: a 4 pixel track over the text rows' right edge
and a thumb (the font's tile 10, a sprite). The window draws the track: on every line then, at the screen's
left on the bars and at the track (WX 163) on the text rows, so its rows are the screen's
(`src/ui/scrollbar.asm`; the bars' window rows are packed otherwise). A press from the thumb's left edge
(x 154) rightwards on the text rows grabs the thumb, there or by its middle elsewhere on the track; the
driver's reports are then the bar's (`ScrollBarHit`, called first in `IGKBMouseAction`) until the button is
let go, and only the thumb moves meanwhile. Letting go queues `KEY_SCROLL` and the view redraws once from
there: the editor's top row and cursor at that place (a large document's window moves around it, the
bottom is Ctrl+End), the browser's list with the selection on the same screen row, HEXVIEW's rows. Views
claim the bar every frame they wait for keys (`ScrollBar`, `ModScrollBar`), so menus, dialogs and other
screens hide it.

In fullscreen (256x224 and 512x448) the SNES draws the bar: `ScrollBarFrame` keeps the same state without
the GB's window, tiles or sprites (the LCD is the transport), and the fullscreen client sends `SCROLLBAR`
when it changes (the track's top line and lines in 256x224's lines, 8 a row or 4 in 512x448's text, and the
thumb's top line; 0 lines without it). The kernel keeps the three bytes and `FarPointer` (`snes/mouse.s`)
draws them with its pointer, and only while the pointer shows: the thumb as OAM entry 2 at x 250, the track
as entries 3 on, 32x32 OBJs at x 252 whose first tile column alone is on screen (7 at most), their tiles by
DMA. Presses from x 250 rightwards on the text rows are the bar's; the box, the OSK and a module's map hide
it. VBlank is short: `PresentCursor` now hides the whole OAM with one DMA (`FarHide`, the resident part's
544-byte table) instead of 640 CPU writes, which took a dozen lines and pushed the bar's last writes past
VBlank's end (lost in Mesen).

In fullscreen the kernel (snes/mouse.s) draws the pointer as OAM entry 1. At 256x224 the overlay (menus, boxes,
the OSK) is BG3 in mode 1 with BG3's priority bit, in front of every OBJ, so FarPointer also points window 1 at
the arrow's pixels a line at a time (HDMA 5: `Window`, `HdmaMap` keeps map.s's channels in $420C) and masks BG3
there on the main screen. Capture now spots a new frame by the NMI's count instead of VBlank's flag: a VBlank
spent without a Capture call (PresentCursor's OAM rewrite and the window's table) skipped that frame's sample,
and the mouse's motion with it (tests/sgb/mouse.lua failed with Mesen's all-ones RAM; MESEN_EXTRA passes Mesen
options to tests/run_sgb_mouse.sh).

`src/sgb/mouse.s` is assembled with cc65's ca65/ld65. SGBMOUSE.DRV includes
both the GB driver and CRC-covered DATA_SND packets uploading the SNES code to
$001800. The BIOS's $0800 command hook installs a private NMI handler and
restores the hook's RTS. MASK_EN freezes the SGB picture for the bulk upload
and releases it after installation. During uploads, acknowledgements and
mailbox reads, the GB keeps its LCD STAT raster interrupts enabled while
masking VBlank, whose controller polling would otherwise interfere with P1.
The normal BIOS H/V IRQ display path remains active.
The handler waits for automatic controller polling, checks the port-2 mouse
signature and clocks the remaining 16 motion bits. It clamps the coordinates
and publishes them through ICD2 controller bytes 2–4, leaving controller 1 to
the BIOS. The GB checks a commit byte before and after each read, rejects a
busy/inconsistent snapshot, and restores player 1 before returning.

Commit bit 0 means mouse present, bits 1/2 are left/right, bits 3–6 are an
activity counter, and bit 7 marks an update in progress. The SNES side queues motion and button transitions; the counter advances
when it publishes the next report. The GB acknowledges each accepted report
with a short DATA_SND write to $001FF0. Reports therefore survive a busy GB
without repeating clicks or refreshing the pointer timeout on idle polls.
The 63-report FIFO coalesces motion within the same button state; if completely
full, it retains earlier edges and replaces its final report with the newest
state so a release is not lost during a long build. Switching drivers, rebooting, resetting the device
or launching a game disables the extra NMI and restores the BIOS vector and
single-controller mode. Failed game loads leave the bridge running. The stop only goes out
while a bridge runs (`SYS_INFO_BRIDGE`, sys_info bit 3: set after the upload, cleared by the stop):
it jumps into the bridge's code, which isn't there after fullscreen's JUMP or EXIT. Leaving fullscreen
for 160x144 loads the driver and its bridge again; for a game it doesn't. The ACK waits 2 frames after
an SGB attribute packet (`SGBPacketAck`, [SGB.md](SGB.md#colours-at-160x144-2026-11-26)): the BIOS takes a
packet a frame, and a lost ACK would stop the reports.

`tests/run_snes_mouse.sh` runs a plain GB harness against the actual SGB1 BIOS
and SNES mouse emulation in Mesen. It exercises the production uploader and P1
reader with LCD interrupts active, signed motion, buttons, clamping, pad 1,
queued clicks while the GB is busy, and uninstall. It requires
`make assemble`, cc65, RGBDS, .NET and the sibling MesenCE build. Override
MESEN_DLL, SGB_BIOS and SGB_BOOT for other locations; defaults use the files in
Downloads. Firmware is copied only to a temporary test directory. The harness
is also built as `build/snes_mouse.gb`.

Gearboy's UI regression injects the three mailbox bytes into its controller
ports because that emulator has no SNES CPU; it checks the actual loaded GB
driver and FatPak UI separately, including the upload freeze, continued LCD
raster updates, and direct browser selection. It does not execute the SNES bridge. The real
BIOS test currently covers the supplied SGB1 ROM; physical SGB and SGB2 testing
remain necessary.
