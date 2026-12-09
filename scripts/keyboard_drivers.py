"""Link replaceable keyboard drivers against this OS's shared state and entries.
Each FPKD v1 file has one 512-byte header followed by the page-15 slot (KB_DRIVER_SIZE bytes).
"""
from pathlib import Path
import binascii, re, struct, subprocess

ROOT = Path(__file__).resolve().parent.parent

def build():
    symbols = {}
    for line in (ROOT / 'bin/GBCOS.sym').read_text().splitlines():
        match = re.match(r'([0-9a-fA-F]+):([0-9a-fA-F]+) (\S+)', line)
        if match: symbols[match[3]] = int(match[2], 16)
    size = int(re.search(r'DEF KB_DRIVER_SIZE EQU \$([0-9A-Fa-f]+)', (ROOT / 'src/keyboard/keyboard.asm').read_text())[1], 16)
    assert symbols["KeyboardDriverStart"] == 0xA000
    assert symbols["KeyboardDriverEnd"] == 0xA000 + size
    work = ROOT / 'build/drivers'
    work.mkdir(exist_ok=True)
    own = '\n'.join((ROOT / ('src/keyboard/' + f)).read_text() for f in
                    ['driver_common.asm', 'driver_igkb.asm', 'driver_igkb2.asm', 'driver_mouse.asm', 'driver_snes_mouse.asm', 'igkb_handlers.asm',
                     'driver_ps2.asm', 'ps2_handlers.asm', 'kb_jump_table.asm', 'ps2_ascii_keymaps.asm'])
    defined = set(re.findall(r'^([A-Za-z_][\w]*):', own, re.M))
    imports = ['DEF %s EQU $%04X' % (name, value) for name, value in symbols.items()
               if re.match(r'^(kb_|sys_info$|sgb_PacketTransfer$|sgb_PacketTransferFast$|SGBPacketAck$|ScrollBarHit$|SNESMouseSelectOne$|SGBInputBegin$|SGBInputEnd$|_mouse_|igkb_|KeyboardDriverInit$|oam_buffer$|_render_|_module_busy$|_PosAtX__far$|_cursor$|_anchor$|_selecting$|_column$|_carets$|_CaretClick$|_redraw$|_moved$|_tb_rows$|tile_buffer$|RenderRowAddress$|mem_CopyVRAM$|fs_mouse$|_screen_cells$|_screen_rows$|FieldClick$)', name) and '.' not in name and name not in defined]
    config = (ROOT / 'src/keyboard/keyboard.asm').read_text().split('SECTION', 1)[0]
    config = '\n'.join(line for line in config.splitlines() if line.startswith('DEF '))
    prelude = '''INCLUDE "src/hardware.inc"
INCLUDE "src/constants.asm"
INCLUDE "src/macros.asm"
''' + config + '\n' + '\n'.join(imports) + '''
SECTION "Driver", ROM0[0]
LOAD "Driver RAM", SRAM[$A000], BANK[15]
KeyboardDriverStart:
  jp KeyboardDriverInit
  jp DRIVER_PROCESS
INCLUDE "src/keyboard/driver_common.asm"
INCLUDE DRIVER_SOURCE
ASSERT @ - KeyboardDriverStart <= KB_DRIVER_SIZE
DS KB_DRIVER_SIZE - (@ - KeyboardDriverStart), 0
ENDL
'''
    subprocess.run(['ca65', '-o', str(work/'mouse.o'), 'src/sgb/mouse.s'], cwd=ROOT, check=True)
    subprocess.run(['ld65', '-C', 'src/sgb/mouse.cfg', '-Ln', str(work/'mouse.lbl'), '-o', str(work/'mouse.bin'), str(work/'mouse.o')], cwd=ROOT, check=True)
    labels = {name.lstrip('.'): int(addr,16) for _,addr,name in (line.split() for line in (work/'mouse.lbl').read_text().splitlines())}
    assert labels['Install'] == 0x1800 and labels['Stop'] == 0x1803
    (work/'mouse_stop.inc').write_text('DEF SGB_MOUSE_STOP EQU $%04X\n' % labels['Stop'])
    assembly = prelude.replace('DRIVER_PROCESS', 'IGKBProcess').replace('DRIVER_SOURCE', '"src/keyboard/driver_igkb.asm"')
    (work / 'igkb.asm').write_text(assembly)
    subprocess.run(['rgbasm', '-o', str(work/'igkb.o'), str(work/'igkb.asm')], cwd=ROOT, check=True)
    subprocess.run(['rgblink', '-o', str(work/'igkb.bin'), str(work/'igkb.o')], cwd=ROOT, check=True)
    assembly = prelude.replace('DRIVER_PROCESS', 'IGKB2Process').replace('DRIVER_SOURCE', '"src/keyboard/driver_igkb2.asm"')
    (work / 'igkb2.asm').write_text(assembly)
    subprocess.run(['rgbasm', '-o', str(work/'igkb2.o'), str(work/'igkb2.asm')], cwd=ROOT, check=True)
    subprocess.run(['rgblink', '-o', str(work/'igkb2.bin'), str(work/'igkb2.o')], cwd=ROOT, check=True)
    assembly = prelude.replace('DRIVER_PROCESS', 'SNESMouseProcess').replace('DRIVER_SOURCE', '"src/keyboard/driver_snes_mouse.asm"')
    (work/'snes.asm').write_text(assembly)
    subprocess.run(['rgbasm', '-o', str(work/'snes.o'), str(work/'snes.asm')], cwd=ROOT, check=True)
    subprocess.run(['rgblink', '-o', str(work/'snes.bin'), str(work/'snes.o')], cwd=ROOT, check=True)
    assembly = prelude.replace('DRIVER_PROCESS', 'SNESMouseProcess').replace('INCLUDE DRIVER_SOURCE',
        'DEF SNES_IGKB_DRIVER EQU 1\nINCLUDE "src/keyboard/driver_snes_mouse.asm"') # the iGKB and the SNES mouse
    (work/'sgbigkb.asm').write_text(assembly)
    subprocess.run(['rgbasm', '-o', str(work/'sgbigkb.o'), str(work/'sgbigkb.asm')], cwd=ROOT, check=True)
    subprocess.run(['rgblink', '-o', str(work/'sgbigkb.bin'), str(work/'sgbigkb.o')], cwd=ROOT, check=True)
    assembly = prelude.replace('DRIVER_PROCESS', 'SNESMouseProcess').replace('INCLUDE DRIVER_SOURCE',
        'DEF SNES_IGKB2_DRIVER EQU 1\nINCLUDE "src/keyboard/driver_snes_mouse.asm"') # iGKBv2 and the SNES mouse
    (work/'sgbigkb2.asm').write_text(assembly)
    subprocess.run(['rgbasm', '-o', str(work/'sgbigkb2.o'), str(work/'sgbigkb2.asm')], cwd=ROOT, check=True)
    subprocess.run(['rgblink', '-o', str(work/'sgbigkb2.bin'), str(work/'sgbigkb2.o')], cwd=ROOT, check=True)
    packets = [bytes([0xb9, 1]) + bytes(14)] # freeze the SGB picture during bootstrap
    snes = (work/'mouse.bin').read_bytes()
    for offset in range(0, len(snes), 11):
        data = snes[offset:offset+11]
        packets.append(bytes([0x79, (0x1800+offset)&255, (0x1800+offset)>>8, 0, len(data)]) + data.ljust(11,b'\0'))
    packets += [bytes([0x79,0,8,0,3,0x4c,0,0x18]) + bytes(8), bytes([0xc9,1]) + bytes(14), bytes([0xb9,0]) + bytes(14)]
    assert len(packets) <= 64, 'SNES upload exceeds driver staging limit'
    (work/'mouse.packets').write_bytes(b''.join(packets))
    images = [('PS2', 1, (ROOT/'bin/GBCOS.BIN').read_bytes()[15*8192:15*8192+size]),
              ('IGKB', 2, (work/'igkb.bin').read_bytes()[:size]), ('SGBMOUSE', 4, (work/'snes.bin').read_bytes()[:size]),
              ('SGBIGKB', 6, (work/'sgbigkb.bin').read_bytes()[:size]), ('IGKB2', 7, (work/'igkb2.bin').read_bytes()[:size]),
              ('SGBIGKB2', 8, (work/'sgbigkb2.bin').read_bytes()[:size])]
    sgb_kinds = (4, 6, 8) # the SNES mouse's: the BIOS bridge's upload
    out = ROOT / 'bin/DRIVERS'
    out.mkdir(exist_ok=True)
    for name, kind, payload in images:
        assert len(payload) == size
        count = len(packets) if kind in sgb_kinds else 0
        if count: payload = payload.ljust((size + 511) // 512 * 512,b'\0') + b''.join(packets) # (the packets after the slot's last block)
        header = struct.pack('<4sBBHHHH', b'FPKD', 1, kind, symbols['kb_type'], symbols['KeyboardDriverInit'],
                             binascii.crc_hqx(payload, 0xFFFF), size)
        header += (ROOT/'bin/GBCOS.BIN').read_bytes()[0x14E:0x150]
        (out/(name+'.DRV')).write_bytes((header + bytes([count])).ljust(512,b'\0') + payload)
        print(f'{name}.DRV: {size} bytes, driver ABI 1')

if __name__ == '__main__': build()
