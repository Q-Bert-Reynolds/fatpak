"""src/constants.h from src/constants.asm: the DEFs C uses, as #defines.

src/constants.asm is the one place for the OS's constants (the PSRAM map, module header offsets, key codes...):
the assembler reads it whole, scripts read it through utils.constants. C gets only the constants its sources
name (src, modules, tests, snes), and what those are defined from, so a change to an asm-only constant leaves
constants.h alone and recompiles no C. The header is rewritten only when its text changes.

usage: python3 scripts/constants_header.py
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'src/constants.asm'
HEADER = ROOT / 'src/constants.h'
C_SOURCES = ['src/**/*.c', 'src/**/*.h', 'modules/**/*.c', 'modules/**/*.h', 'tests/*.c', 'tests/*.cpp',
             'tests/*.h', 'snes/*.c', 'snes/*.h']
DEF = re.compile(r'\s*DEF\s+(\w+)\s+EQU\s+([^;]*)')


def used_names():
    """every identifier in the C sources (comments and all: a name in a comment costs a #define, no more)"""
    names = set()
    for pattern in C_SOURCES:
        for path in ROOT.glob(pattern):
            if path != HEADER:
                names.update(re.findall(r'\b[A-Za-z_]\w*\b', path.read_text(errors='ignore')))
    return names


def needed(lines, used):
    """the DEFs C uses, and the DEFs their values name"""
    values = {m.group(1): m.group(2) for m in map(DEF.match, lines) if m}
    keep, todo = set(), [n for n in values if n in used]
    while todo:
        name = todo.pop()
        if name not in keep:
            keep.add(name)
            todo += [n for n in re.findall(r'\b\w+\b', values[name]) if n in values]
    return keep


def convert(line):
    code, semi, comment = line.partition(';')
    code = re.sub(r'\$([0-9A-Fa-f]{4})\b', r'0x\1u', code)  # 16 bit addresses and sizes are unsigned: TB_SIZE fits
    code = code.replace('DEF ', '#define ').replace(' EQU ', ' ')
    code = re.sub(r'%([01]+)\b', r'0b\1', code)
    code = re.sub(r'\$([0-9A-Fa-f]+)\b', r'0x\1', code)
    return code + ('//' + comment.replace(';', '//') if semi else '')


def header():
    lines = SOURCE.read_text(encoding='utf8').split('\n')
    keep = needed(lines, used_names())
    out = ['// Generated from src/constants.asm by scripts/constants_header.py: the constants C uses. Edit that.',
           '#ifndef CONSTANTS', '#define CONSTANTS', '']
    for block in '\n'.join(lines).split('\n\n'):  # a section (blank lines between): left out if C uses none of it
        defs = [m.group(1) for m in map(DEF.match, block.split('\n')) if m]
        if defs and not keep.intersection(defs):
            continue
        out += [convert(line) for line in block.split('\n') if not (DEF.match(line) and DEF.match(line).group(1) not in keep)]
        out.append('')
    return '\n'.join(out).rstrip('\n') + '\n\n#endif //CONSTANTS\n'


def main():
    text = header()
    if not HEADER.exists() or HEADER.read_text(encoding='utf8') != text:  # every C file includes it
        HEADER.write_text(text, encoding='utf8')
        print('constants.h written')


if __name__ == '__main__':
    main()
