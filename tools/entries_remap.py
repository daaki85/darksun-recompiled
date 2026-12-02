"""Move a mod build's saved entry lists (entries/ds1o-*, ds2o-*) to where the image builder now puts
the overlay modules (tools/build_image.py's low_modules, or anything else that moves them).

    python3 tools/entries_remap.py OLD_LAYOUT.json NEW_LAYOUT.json entries/<dir> ...

Each address inside an overlay module's old place (OLD_LAYOUT's modules) goes to the same offset in
that module's new place (NEW_LAYOUT's); every other address (the resident image, the heap, the
helper, the HMA) stays, as do symbolic ones (@label+N, carry.txt's). Both layouts must be the same
game and helper (the same modules). Used once, 2026-12-01, for the closer fit of the modules kept
below the video memory.
"""
import json
import os
import re
import sys

TOKEN = re.compile(r'(?<![@+\w])([0-9A-F]{5})(?![\w])')


def module_map(old_path, new_path):
    old, new = json.load(open(old_path))['modules'], json.load(open(new_path))['modules']
    if [m['size'] for m in old] != [m['size'] for m in new]:
        sys.exit('the two layouts have different modules')
    return [(o['seg'] * 16, o['size'], n['seg'] * 16) for o, n in zip(old, new) if o['seg'] and o['size']]


def remap(addr, spans):
    for lo, size, to in spans:
        if lo <= addr < lo + size:
            return addr - lo + to
    return addr


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    spans = module_map(argv[0], argv[1])
    for d in argv[2:]:
        moved = 0
        for f in ('misses.txt', 'inside.txt', 'carry.txt'):
            path = os.path.join(d, f)
            if not os.path.exists(path):
                continue
            out = []
            for line in open(path).read().splitlines():
                if line.startswith('#'):
                    out.append(line)
                    continue

                def sub(m):
                    nonlocal moved
                    a = int(m.group(1), 16)
                    b = remap(a, spans)
                    moved += a != b
                    return f'{b:05X}'
                out.append(TOKEN.sub(sub, line))
            with open(path, 'w') as fh:
                fh.write(''.join(x + '\n' for x in out))
        print(f'{d}: {moved} addresses moved with their modules')


if __name__ == '__main__':
    main(sys.argv[1:])
