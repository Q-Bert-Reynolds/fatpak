"""A make dependency file from `sdcc -M`'s output: the target, then every file it read, as paths from the repo
root (src/fatfs/../constants.h is src/constants.h, so make ties it to that header's rule), each with an
empty rule of its own (a header that's removed or renamed isn't an error).

usage: sdcc -msm83 -M file.c | python3 scripts/c_deps.py target > target.d
"""
import os
import sys


def main(target):
    text = sys.stdin.read().replace('\\\n', ' ')
    files = text.partition(':')[2].split()
    deps = []
    for f in files:
        f = os.path.relpath(os.path.normpath(f))
        if not f.startswith('..') and not os.path.isabs(f) and f not in deps:  # (SDCC's own headers: not ours)
            deps.append(f)
    print(f'{target}: ' + ' '.join(deps))
    for f in deps[1:]:
        print(f'{f}:')


if __name__ == '__main__':
    main(sys.argv[1])
