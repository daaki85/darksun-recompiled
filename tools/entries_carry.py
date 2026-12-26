#!/usr/bin/env python3
"""The mod's entry-point lists carried from one release of its helper to the next.

A mod build's lists (entries/ds1o-<md5>/, entries/ds2o-<md5>/: tools/entries.sh) hold linear
addresses, and most of them are in the helper's own code (DSCLOG.EXE, DSCLOG2.EXE), which moves
with every release of the helper. Saved with them, carry.txt writes each address the way it
survives a new release:

  - an address in the game's code (below the helper) or in the HMA: as it is (they do not move);
  - an address in the helper's code: `@label+N.sig`, N instructions on from a label of nasm's map
    (`map all`: every label, local ones too), sig a checksum of those N instructions' mnemonics
    and lengths' kinds, so a routine whose code changed before that point is not trusted;
  - an address in the room the helper keeps for the game's moved segments (seg_space): `@seg_space+Xh`,
    a byte offset (the game's code copied there keeps its shape);
  - an address in one of the game's overlay modules: `@mod<N>+Xh`, an offset in module N. The image
    builder fits the modules into what memory the helper leaves, below the video memory and above the
    helper, so a helper of another size moves each of them its own way;
  - `@end+Xh`, past the helper's image: how a carry.txt from before 2026-12-25 has the modules above the
    helper. It held only while the builder fitted them alike. From such a file (no `@mod` in its first
    line) nothing in a module is taken: one wild entry ran on past the overlays over the BIOS's stubs,
    and Wake of the Ravager ended as it started;
  - an address the walk can't reach (data among the instructions, as `call X / db ARG`):
    `@label+Xh=crc`, bytes, with a checksum of the bytes from the label to just past it.

`resolve` reads a carry.txt against the helper of the build at hand: what still matches comes
back as addresses, what doesn't is dropped. tools/build_game.py uses it when the repository has no
lists for the helper a player has (a release of the mod newer than this program's): the lists of
every earlier release, carried, instead of nothing.

    python3 tools/entries_carry.py save ENTRIES_DIR MOD_DOS --layout BUILD/layout.json
    python3 tools/entries_carry.py resolve CARRY_TXT... --mod-dos MOD_DOS --tag ds1o --layout BUILD/layout.json [--out BUILD]
    python3 tools/entries_carry.py check [ENTRIES]     (CI: every mod release's lists have a carry.txt)
"""
import argparse
import json
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import helper_symbols  # noqa: E402

HELPERS = {'ds1o': ('DSCLOG.EXE', 'dsclog.asm'), 'ds2o': ('DSCLOG2.EXE', 'dsclog2.asm')}
RAW_LABELS = ('seg_space',)         # room the game's code is copied into: offsets in bytes
BY_MODULE = 'the overlays by module'   # in a carry.txt's first line
MAX_STEPS = 4000                    # instructions walked from a label at most


class Helper:
    """A helper's image (its EXE less the MZ header), its labels from nasm's map, its code sections."""

    def __init__(self, mod_dos, tag):
        exe_name, asm_name = HELPERS[tag]
        exe = os.path.join(mod_dos, exe_name)
        asm = os.path.join(mod_dos, asm_name)
        if not os.path.exists(asm):
            asm = os.path.join(mod_dos, asm_name.upper())
        text, image, listing = helper_symbols.assemble_listed(asm)
        data = open(exe, 'rb').read()
        if text is None or image != data:
            raise SystemExit(f'{asm}: nasm is needed, and the source must assemble to {exe}')
        hdr = struct.unpack_from('<H', data, 8)[0] * 16
        self.image = data[hdr:]
        self.md5 = __import__('hashlib').md5(data).hexdigest()[:8]
        self.labels = {}
        for m in re.finditer(r'^\s*([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([\w.@$?]+)\s*$', text, re.M):
            self.labels.setdefault(m.group(3), int(m.group(1), 16) - hdr)
        self.by_place = sorted((o, n) for n, o in self.labels.items() if 0 <= o < len(self.image))
        secs = helper_symbols.sections(asm, assembled=(text, image)) or {}
        self.parts = list(secs.values())            # (tailz too, DSCLOG2's buffers: nothing there is code, #400)
        self.instructions = helper_symbols.instructions(listing, secs)

    def is_code(self, off):
        """Whether the image has an instruction at OFF, or it is none of the image's to say: the room for the game's moved
        segments, and all outside the helper."""
        room = self.labels.get('seg_space')
        return off in self.instructions or not any(a <= off < a + n for a, n in self.parts) or \
            (room is not None and self.label_before(off)[0] == room)

    def label_before(self, off):
        lo, hi, best = 0, len(self.by_place) - 1, None
        while lo <= hi:
            mid = (lo + hi) // 2
            if self.by_place[mid][0] <= off:
                best = self.by_place[mid]; lo = mid + 1
            else:
                hi = mid - 1
        # among labels at that same place prefer a global one (it outlives local renames less often)
        if best:
            same = [n for o, n in self.by_place if o == best[0]]
            same.sort(key=lambda n: ('.' in n, len(n)))
            return best[0], same[0]
        return None

    def walk(self, start, steps=None, until=None):
        """Instructions from start: (end offset, count, signature), stopping after `steps` of them
        or at offset `until`; None when the walk can't get there (data, the end of the image)."""
        from dsimage import Decoder
        d = Decoder(self.image[start:start + 0x10000])
        pos, n, sig = start, 0, 0
        try:
            while (steps is None or n < steps) and (until is None or pos < until) and n < MAX_STEPS:
                ins = d.decode_one()
                if not ins or ins.length <= 0:
                    return None
                sig = zlib.crc32(f'{ins.mnemonic}/{ins.length}'.encode(), sig)
                pos += ins.length; n += 1
        except Exception:
            return None
        if until is not None and pos != until:
            return None
        return pos, n, sig & 0xFFFF


def module_places(layout):
    """{module's number: (its linear address, its size)} of a build's layout.json."""
    return {m['index']: (m['seg'] * 16, m['size']) for m in layout['modules'] if m['seg'] and m['size']}


def module_at(addr, modules):
    return next((n for n, (at, size) in modules.items() if at <= addr < at + size), None)


def to_symbolic(addr, helper, tsr_lin, modules):
    n = module_at(addr, modules)
    if n is not None:
        return f'@mod{n}+{addr - modules[n][0]:X}h'
    off = addr - tsr_lin
    if off < 0 or addr >= 0x100000:
        return f'{addr:05X}'                          # the game's own code, the HMA: they don't move
    if off >= len(helper.image):
        return None                                   # (between the helper and the overlays, or past them: a wild jump)
    lb = helper.label_before(off)
    if not lb:
        return None
    place, name = lb
    if 'seg_space' in helper.labels and off >= helper.labels['seg_space'] and \
            any(n in RAW_LABELS for o, n in helper.by_place if o == place):
        return f'@seg_space+{off - helper.labels["seg_space"]:X}h'
    w = helper.walk(place, until=off)
    if w is not None:
        return f'@{name}+{w[1]}.{w[2]:04x}'
    # data among the instructions (`call X / db ARG`): the bytes from the label to just past the
    # address, which must come back the same
    span = helper.image[place:off + 8]
    return f'@{name}+{off - place:X}h={zlib.crc32(span) & 0xFFFF:04x}'


def from_symbolic(tok, helper, tsr_lin, modules, by_module):
    if not tok.startswith('@'):
        addr = int(tok, 16)
        return addr if by_module or module_at(addr, modules) is None else None
    m = re.match(r'@mod(\d+)\+([0-9A-Fa-f]+)h$', tok)
    if m:
        at, size = modules.get(int(m.group(1)), (0, 0))
        return at + int(m.group(2), 16) if int(m.group(2), 16) < size else None
    if tok.startswith('@end+'):
        return None
    m = re.match(r'@seg_space\+([0-9A-Fa-f]+)h$', tok)
    if m:
        base = helper.labels.get('seg_space')
        return None if base is None else tsr_lin + base + int(m.group(1), 16)
    m = re.match(r'@([\w.@$?]+)\+([0-9A-Fa-f]+)h=([0-9a-f]{4})$', tok)
    if m:
        base = helper.labels.get(m.group(1))
        if base is None:
            return None
        off = base + int(m.group(2), 16)
        if f'{zlib.crc32(helper.image[base:off + 8]) & 0xFFFF:04x}' != m.group(3):
            return None
        return tsr_lin + off
    m = re.match(r'@([\w.@$?]+)\+(\d+)\.([0-9a-f]{4})$', tok)
    if not m or m.group(1) not in helper.labels:
        return None
    start = helper.labels[m.group(1)]
    w = helper.walk(start, steps=int(m.group(2)))
    if w is None or w[1] != int(m.group(2)) or f'{w[2]:04x}' != m.group(3):
        return None
    return tsr_lin + w[0]


def save(entries_dir, mod_dos, layout):
    tag = os.path.basename(entries_dir.rstrip('/')).split('-')[0]
    helper = Helper(mod_dos, tag)
    tsr_load, modules = layout['tsr']['load'], module_places(layout)
    tsr_lin = tsr_load * 16
    out, kept, lost = [f'# helper {helper.md5}, loaded at {tsr_load:04X}h, {BY_MODULE} (tools/entries_carry.py)'], 0, 0
    for f in ('misses.txt', 'inside.txt'):
        p = os.path.join(entries_dir, f)
        if not os.path.exists(p):
            continue
        for line in open(p).read().splitlines():
            toks = line.split()
            if not toks:
                continue
            sym = [to_symbolic(int(t, 16), helper, tsr_lin, modules) for t in toks]
            if None in sym:
                lost += 1
                continue
            out.append(f'{f[:-4]} ' + ' '.join(sym)); kept += 1
    open(os.path.join(entries_dir, 'carry.txt'), 'w').write('\n'.join(out) + '\n')
    return kept, lost


def resolve(carry_files, mod_dos, tag, layout):
    """{'misses': [lines], 'inside': [lines]} of every carry.txt given, read against this helper."""
    helper = Helper(mod_dos, tag)
    tsr_lin, modules = layout['tsr']['load'] * 16, module_places(layout)
    got = {'misses': [], 'inside': []}
    seen = {'misses': set(), 'inside': set()}
    kept = lost = 0
    for cf in carry_files:
        text = open(cf).read()
        by_module = BY_MODULE in text.split('\n', 1)[0]
        for line in text.splitlines():
            if not line or line.startswith('#'):
                continue
            kind, *toks = line.split()
            # (old lists hold tables as code, DSCLOG2's site_table: from an early seeding, #389)
            addrs = [from_symbolic(t, helper, tsr_lin, modules, by_module) for t in toks]
            if None in addrs or kind not in got or not helper.is_code(addrs[0] - tsr_lin):
                lost += 1
                continue
            if addrs[0] in seen[kind]:
                continue
            seen[kind].add(addrs[0]); kept += 1
            got[kind].append(' '.join(f'{a:05X}' for a in addrs))
    return got, kept, lost


def merge_into(out_dir, got):
    for kind, lines in got.items():
        dst = os.path.join(out_dir, kind + '.txt')
        old = open(dst).read().splitlines() if os.path.exists(dst) else []
        have, keep = set(), []
        for line in old + lines:
            w = line.split()
            if w and w[0] not in have:
                have.add(w[0]); keep.append(line)
        open(dst, 'w').write(''.join(x + '\n' for x in keep))


def carry_files(entries_root, tag):
    """Every saved release's carry.txt for this build (by name: the order changes nothing but which
    of two lines for one interior address is kept, and those agree)."""
    out = []
    for name in os.listdir(entries_root):
        p = os.path.join(entries_root, name, 'carry.txt')
        if name.startswith(tag + '-') and os.path.exists(p):
            out.append(p)
    return sorted(out)


TOKEN = re.compile(r'^(?:[0-9A-F]{5,6}|@mod\d+\+[0-9A-F]+h|@end\+[0-9A-F]+h|@seg_space\+[0-9A-F]+h|'
                   r'@[\w.@$?]+\+[0-9A-F]+h=[0-9a-f]{4}|@[\w.@$?]+\+\d+\.[0-9a-f]{4})$')


def check(root):
    """Problems with the saved lists' carry.txt files: [] when every mod release has one, well formed."""
    bad = []
    for name in sorted(os.listdir(root)):
        if name.split('-')[0] not in HELPERS or '-' not in name:
            continue
        p = os.path.join(root, name, 'carry.txt')
        if not os.path.exists(p):
            bad.append(f'{name}: no carry.txt (tools/entries.sh save writes it)')
            continue
        lines = [l for l in open(p).read().splitlines() if l and not l.startswith('#')]
        if not lines:
            bad.append(f'{name}: carry.txt is empty')
        for l in lines:
            kind, *toks = l.split()
            if kind not in ('misses', 'inside') or not toks or not all(TOKEN.match(t) for t in toks):
                bad.append(f'{name}: carry.txt: {l}')
                break
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('save'); s.add_argument('entries_dir'); s.add_argument('mod_dos')
    s.add_argument('--layout', required=True, help="the build's layout.json")
    r = sub.add_parser('resolve'); r.add_argument('carry', nargs='+'); r.add_argument('--mod-dos', required=True)
    r.add_argument('--tag', required=True); r.add_argument('--layout', required=True, help="the build's layout.json")
    r.add_argument('--out', help='merge into this build folder\'s lists')
    c = sub.add_parser('check'); c.add_argument('entries', nargs='?',
                                                 default=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'entries'))
    a = ap.parse_args()
    if a.cmd == 'check':
        bad = check(a.entries)
        for b in bad:
            print(b)
        sys.exit(1 if bad else 0)
    if a.cmd == 'save':
        kept, lost = save(a.entries_dir, a.mod_dos, json.load(open(a.layout)))
        print(f'{a.entries_dir}: {kept} lines carried, {lost} left out')
    else:
        got, kept, lost = resolve(a.carry, a.mod_dos, a.tag, json.load(open(a.layout)))
        if a.out:
            merge_into(a.out, got)
        else:
            for k, lines in got.items():
                for line in lines:
                    print(k, line)
        print(f'{kept} carried, {lost} left out', file=sys.stderr)


if __name__ == '__main__':
    main()
