"""Move the saved entry lists (entries/) to a new load segment of the game (tools/build_image.py's PSP_SEG).

    python3 tools/entries_rebase.py OLD_LOAD NEW_LOAD entries/*

The lists are linear addresses. Everything of the game's from its load segment up to the modules
kept below the video memory moves with the load segment: the resident image, and the heap above it
(code a run found there, the sound drivers' calls, sits at the same place from the load segment, as
the game lays its memory out the same way wherever it is loaded). What doesn't move: the modules
below the video memory (put down from A000h), the helper and the overlays above it, the HMA. An
address below the old load segment was nothing of the game's (the interrupt vectors, the BIOS's
data: a wild jump a run once noted) and is dropped from the misses; lines of inside.txt and
carry.txt keep it as it is. Symbolic addresses in carry.txt (@label+N) are the helper's and stay.

Used once, 2026-12-01, for 0810h -> 00A0h (PSP 0800h -> 0090h).
"""
import os
import re
import sys

LOW_MODULES = 0x97000    # under every build's modules below the video memory, over every heap seen
TOKEN = re.compile(r'(?<![@+\w])([0-9A-F]{5})(?![\w])')


def rebase_line(line, old, new, misses):
    lo = old * 16
    shift = (new - old) * 16
    toks = TOKEN.findall(line)
    if misses and toks and int(toks[0], 16) < lo:
        return None
    return TOKEN.sub(lambda m: f'{int(m.group(1), 16) + shift:05X}'
                     if lo <= int(m.group(1), 16) < LOW_MODULES else m.group(1), line)


def rebase_file(path, old, new):
    out, dropped = [], 0
    name = os.path.basename(path)
    for line in open(path).read().splitlines():
        if line.startswith('#') or not line.strip():
            out.append(line)
            continue
        misses = name == 'misses.txt' or line.startswith('misses ')
        r = rebase_line(line, old, new, misses)
        if r is None:
            dropped += 1
        else:
            out.append(r)
    with open(path, 'w') as f:
        f.write(''.join(x + '\n' for x in out))
    return dropped


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    old, new = int(argv[0], 16), int(argv[1], 16)
    for d in argv[2:]:
        dropped = 0
        for f in sorted(os.listdir(d)):
            if f in ('misses.txt', 'inside.txt', 'carry.txt'):
                dropped += rebase_file(os.path.join(d, f), old, new)
        print(f'{d}: moved from {old:04X}h to {new:04X}h' + (f', {dropped} addresses below the game dropped' if dropped else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
