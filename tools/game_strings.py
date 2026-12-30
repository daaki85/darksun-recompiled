#!/usr/bin/env python3
"""Put a translation's text in place of the game's own strings, longer ones included.

The text DSUN.EXE draws itself (spell names, menus, messages: the GFF files hold the rest) is a
run of NUL-terminated strings in the game's data block, DGROUP, packed end to end. A translation
that is no longer than the English fits where the English was. A longer one has to go somewhere
else, and everything that points at the old place has to point at the new one. This does that
in a build folder, after tools/find_funcs.py (which knows every instruction) and before
tools/lift.py (which bakes the code's numbers into the C):

  1. The room. DGROUP ends with the start-up's uninitialised data (BSS), then the stack; past it
     the far heap. The start-up (Borland's C0) sizes DGROUP from the BSS's end, a constant in its
     code, and keeps the same constant in two words of its own (DS:9Ah, 9Ch: the near heap's
     start and the stack check's limit). Raising the three moves the stack up by the room the
     longer strings need, which then sits right after the BSS, where the start-up never clears.
     It costs the far heap that many bytes. Both games' start-ups are the same.
  2. The references, found from the code and the data:
       - an instruction's 16-bit immediate (`push 2E6Ah`, `mov ax, 2E6Ah`, `mov word [x], 2E6Ah`),
         when the instructions round it name DS or SS (a far pointer to a string is built with
         DGROUP's segment: the game's code is large-model, so every string pointer is far) and
         the number is used as a pointer is (pushed, or stored or returned beside DS): a string can
         sit at the same number as a video port (3D4h) or a factor (2710h, ten thousand);
       - a far pointer in data, the offset followed by DGROUP's segment;
       - a near pointer in a table: the offset among others at the same stride that point at
         other strings (the spell list's names are those).
     A string with none of these is left as it was, and the report says so. The report also lists
     what this left alone: the same number in code with nothing naming DGROUP beside it (the
     graphics library's own data has numbers like these), and instructions that read DGROUP at the
     string's offset directly, which keep reading the English (often another segment's data:
     whether an instruction's DS is DGROUP is not known here).
  3. The text. A moved string's old place keeps the English, so a place this missed shows
     English rather than something broken.

The file is the player's, DSUN_STRINGS.TXT beside the game's DSUN.EXE: one string a line,

    DISPEL EVIL<TAB>the translation
    @2E6A<TAB>the translation        (the string at that offset of DGROUP, when the text is not enough)

as raw 8-bit bytes (the codes of the game's font, whatever the translation draws there), with
\\t, \\n, \\r, \\\\ and \\xHH for what a line cannot hold. Lines starting with # are notes. A UTF-8 mark at
the file's start (Notepad's) is passed over. Every string of the game with exactly the text on
the left (a whole string, not part of one) is replaced. The report, strings.log in the build folder, says what became of each line.

    python3 tools/game_strings.py build/ds1 game/ds1/DSUN_STRINGS.TXT
    python3 tools/game_strings.py build/ds1 --check     (no file: what the game's strings would take)
"""
import argparse
import json
import os
import struct
import sys

from dsimage import Image, OpType

FILE_NAME = 'DSUN_STRINGS.TXT'      # beside DSUN.EXE: tools/build_game.py and runtime/build.c look for it
STACK_MARGIN = 0x10                 # DGROUP's top (its stack's) stays below 64 KB by this much
NEAR = 12                           # instructions either side of an immediate that may name DGROUP (DS, SS)
STUB = 5                            # the bytes of an overlay's stub in the image: jmp far seg:off
STRIDES = range(2, 65)              # the strides a table of near pointers is looked for at


class StringsError(Exception):
    pass


def u16(b, o):
    return b[o] | (b[o + 1] << 8)


# ---- the file ----------------------------------------------------------------------------------

HEX_DIGITS = b'0123456789abcdefABCDEF'
BOM = b'\xef\xbb\xbf'                    # UTF-8's mark, which Notepad may put first (#190)


def unescape(raw):
    out, i = bytearray(), 0
    while i < len(raw):
        c = raw[i]
        if c == 0x5C and i + 1 < len(raw):            # backslash
            n = raw[i + 1]
            if n in b'tnr\\':
                out.append({0x74: 9, 0x6E: 10, 0x72: 13, 0x5C: 0x5C}[n]); i += 2; continue
            hh = raw[i + 2:i + 4]
            if n == 0x78 and len(hh) == 2 and all(c in HEX_DIGITS for c in hh):   # \xHH: two hex digits, no
                out.append(int(hh, 16)); i += 4; continue                       # space or sign (#190)
        out.append(c); i += 1
    return bytes(out)


def read_file(path):
    """[(line number, key, new text)]: key is bytes (the English) or an int (@offset)."""
    entries = []
    data = open(path, 'rb').read()
    if data.startswith(BOM):                      # (an editor's mark, not the first line's English)
        data = data[len(BOM):]
    for n, line in enumerate(data.split(b'\n'), 1):
        line = line.rstrip(b'\r')
        if not line.strip() or line.lstrip().startswith(b'#'):
            continue
        if b'\t' not in line:
            raise StringsError(f'{os.path.basename(path)} line {n}: no tab between the English and the translation')
        left, right = line.split(b'\t', 1)
        new = unescape(right)
        if 0 in new:
            raise StringsError(f'{os.path.basename(path)} line {n}: a translation cannot hold a NUL (\\x00)')
        if left.startswith(b'@'):
            try:
                key = int(left[1:].decode('ascii'), 16)
            except ValueError:
                raise StringsError(f'{os.path.basename(path)} line {n}: @ wants a hexadecimal offset')
        else:
            key = unescape(left)
            if not key:
                raise StringsError(f'{os.path.basename(path)} line {n}: nothing before the tab')
        entries.append((n, key, new))
    return entries


# ---- the game ----------------------------------------------------------------------------------

class Game:
    def __init__(self, build):
        self.img = Image(build)
        self.mem = bytearray(self.img.mem)
        lay = self.img.layout
        self.dseg = lay['dgroup']
        self.dg = self.dseg * 16
        self.startup(lay['entry']['cs'] * 16 + lay['entry']['ip'])
        self.funcs = json.load(open(os.path.join(build, 'functions.json')))
        self.scan()

    def startup(self, entry):
        """The start-up's constants: where BSS starts and ends, and where the stack's length is."""
        code = bytes(self.mem[entry:entry + 0x200])
        i = code.find(b'\x8B\x3E')                    # mov di, [_stklen]
        j = code.find(b'\x81\xC7', i)                 # add di, <end of BSS>
        if i < 0 or j < 0 or j - i > 0x20:
            raise StringsError('the start-up is not the one this knows (no `add di, <end>`)')
        self.stklen_at = u16(code, i + 2)
        self.end = u16(code, j + 2)
        self.end_imm = entry + j + 2
        k = code.find(b'\x03\x3E', i)                 # add di, [_heaplen]
        self.heaplen_at = u16(code, k + 2) if 0 <= k < j + 0x10 else None
        m = code.find(b'\xB9' + struct.pack('<H', self.end))     # mov cx, <end> (the BSS clear), after mov di, <start>
        if m < 3 or code[m - 3] != 0xBF:
            raise StringsError('the start-up is not the one this knows (no BSS clear)')
        self.bss = u16(code, m - 2)
        self.end_words = [o for o in range(0, 0x100, 2) if u16(self.mem, self.dg + o) == self.end]
        if len(self.end_words) != 2:
            raise StringsError(f'the start-up keeps the end of BSS in {len(self.end_words)} words, not 2')

    def room(self):
        """How many bytes DGROUP can grow by: its stack's top stays under 64 KB."""
        top = self.end + u16(self.mem, self.dg + self.stklen_at)
        if self.heaplen_at is not None:
            top += u16(self.mem, self.dg + self.heaplen_at)
        return 0x10000 - STACK_MARGIN - top

    def scan(self):
        """Every instruction's bytes, immediates and displacements."""
        self.code = bytearray(len(self.mem))
        self.imm = {}                                 # value -> [(linear of the word, function, index)]
        self.disp = {}                                # value -> [linear of the instruction]
        self.listing = {}                             # function -> [(ip, ins)]
        self.own_ds = set()                           # functions that load DS themselves (a library's own data)
        for m in self.img.layout['modules']:          # the overlays' stubs are code too: a far jump each, whose
            if m['seg'] is not None:                  # bytes can hold any number (Shattered Lands' "Blind", 201Fh)
                for s in m['stubs']:
                    self.code[s['stub']:s['stub'] + STUB] = b'\x01' * STUB
        for key, f in self.funcs.items():
            cs = f['cs']
            ins_list = []
            for ip in sorted(set(f['ips'])):
                ins = self.img.decode_at(cs, ip)
                if ins is None:
                    continue
                ins_list.append((ip, ins))
                lin = cs * 16 + ip
                self.code[lin:lin + ins.length] = b'\x01' * ins.length
            self.listing[key] = ins_list
            if any(ins.mnemonic == 'mov' and ins.op1 is not None and ins.op1.type == OpType.SREG and ins.op1.reg == 3
                   for _, ins in ins_list):
                self.own_ds.add(key)
            for n, (ip, ins) in enumerate(ins_list):
                lin = cs * 16 + ip
                for op in (ins.op1, ins.op2):
                    if op is None:
                        continue
                    v = op.disp & 0xFFFF
                    if op.type == OpType.IMM16 and ins.mnemonic in ('push', 'mov') and ins.raw[-2:] == struct.pack('<H', v):
                        self.imm.setdefault(v, []).append((lin + ins.length - 2, key, n))
                    elif (op.type in (OpType.MEM, OpType.MOFFS) and v and key not in self.own_ds
                          and (ins.seg_override or op.seg or 'ds') == 'ds' and op.base != 'bp'):
                        self.disp.setdefault(v, []).append(lin)     # (DGROUP's, in the large model)

    def names_ds(self, key, n):
        """Whether an instruction near the n-th of a function names DS or SS (builds a far pointer)."""
        if key in self.own_ds:
            return False
        lst = self.listing[key]
        for _, ins in lst[max(0, n - NEAR):n + NEAR + 1]:
            for op in (ins.op1, ins.op2):
                if op is not None and op.type == OpType.SREG and op.reg in (2, 3):     # ss, ds
                    return True
                if op is not None and op.type == OpType.IMM16 and (op.disp & 0xFFFF) == self.dseg:
                    return True
        return False

    def as_pointer(self, key, n):
        """Whether the n-th instruction of a function uses its immediate as a far pointer's offset: it
        pushes it; stores it just after DS's own word; or puts it in a register that is pushed next (after
        a jump too: one of two strings chosen), or that goes back to the caller with DS in DX."""
        lst = self.listing[key]
        ins = lst[n][1]
        if ins.mnemonic == 'push':
            return True
        if n and lst[n - 1][1].mnemonic == 'mov':
            to, what = lst[n - 1][1].op1, lst[n - 1][1].op2
            names = (what.type == OpType.SREG and what.reg in (2, 3)
                     or what.type == OpType.IMM16 and (what.disp & 0xFFFF) == self.dseg)
            if names and (to.type != OpType.REG16) == (ins.op1.type != OpType.REG16):
                return True                           # mov [x+2], ds / mov [x], imm; mov dx, ds / mov ax, imm
        if ins.op1.type != OpType.REG16 or n + 1 >= len(lst):
            return False
        after = lst[n + 1][1]
        if after.mnemonic == 'jmp' and after.op1 is not None and after.op1.type in (OpType.REL8, OpType.REL16):
            after = next((i for ip, i in lst if ip == after.op1.disp), None)
        return (after is not None and after.mnemonic == 'push' and after.op1.type == OpType.REG16
                and after.op1.reg == ins.op1.reg)

    def starts(self):
        """Every string's start in DGROUP's initialised data: after a NUL, two or more printable
        characters (or tab, CR, LF) up to the next NUL."""
        d, dg, out = self.mem, self.dg, set()
        ok = set(range(0x20, 0x7F)) | {9, 10, 13}
        o = 1
        while o < self.bss:
            if d[dg + o - 1] == 0 and d[dg + o] in ok:
                e = o
                while e < self.bss and d[dg + e] in ok:
                    e += 1
                if e < self.bss and d[dg + e] == 0 and e - o >= 2:
                    out.add(o)
                o = e + 1
            else:
                o += 1
        return out

    def find(self, key):
        """The DGROUP offsets of the whole strings with this text (or the one at @offset)."""
        d, dg = self.mem, self.dg
        if isinstance(key, int):
            if not (0 < key < self.bss) or d[dg + key - 1] != 0 or d[dg + key] == 0:
                return []
            return [key]
        found, o = [], 0
        while True:
            o = bytes(d[dg:dg + self.bss]).find(key, o)
            if o < 0:
                return found
            if d[dg + o + len(key)] == 0 and (o == 0 or d[dg + o - 1] == 0):
                found.append(o)
            o += 1

    def refs(self, off, starts):
        """The places that point at the string at OFF: ([(kind, linear of the word)], [doubts])."""
        found, doubts = [], []
        alone = set()
        for lin, key, n in self.imm.get(off, []):
            if self.names_ds(key, n):
                if self.as_pointer(key, n):
                    found.append(('code', lin))
                else:
                    doubts.append(f'the number {off:04X} in the code at {lin:05X}, not used as a pointer: left alone')
            else:
                alone.add(lin)
        if alone:
            doubts.append(f'the number {off:04X} in the code at {", ".join(f"{x:05X}" for x in sorted(alone))}, '
                          f'with nothing naming DGROUP beside it: left alone')
        reads = sorted(set(self.disp.get(off, [])))
        if reads:
            doubts.append(f'read in place by {len(reads)} instruction{"s" if len(reads) > 1 else ""} '
                          f'({", ".join(f"{x:05X}" for x in reads[:4])}{", ..." if len(reads) > 4 else ""}): '
                          f'if they read this string, they show the English')
        w, seg = struct.pack('<H', off), struct.pack('<H', self.dseg)
        mem, lim = bytes(self.mem), len(self.mem) - 4
        p = mem.find(w)
        while 0 <= p < lim:
            if not self.code[p] and not self.code[p + 1]:
                if mem[p + 2:p + 4] == seg:
                    found.append(('far', p))
                elif self.in_table(p, off, starts):
                    found.append(('table', p))
            p = mem.find(w, p + 1)
        return found, doubts

    def in_table(self, p, off, starts):
        """Whether the word at P sits in a table of near pointers to strings: three of the four
        words two and one strides either side of it point at other strings, each a different one."""
        mem = self.mem
        for s in STRIDES:
            seen = {off}
            for q in (p - 2 * s, p - s, p + s, p + 2 * s):
                if 0 <= q < len(mem) - 1 and not self.code[q]:
                    v = u16(mem, q)
                    if v in starts and v not in seen:
                        seen.add(v)
            if len(seen) >= 4:
                return True
        return False


# ---- applying ----------------------------------------------------------------------------------

def apply(build, path, log=None):
    """Put the file's strings in the build folder's image. Returns the report's lines."""
    entries = read_file(path)
    g = Game(build)
    if g.img.layout.get('strings'):
        raise StringsError(f'{build}\'s image already has a translation\'s text: make the image again '
                           f'(tools/build_image.py) before putting one in')
    starts = g.starts()
    mem, dg = g.mem, g.dg
    report = [f'{os.path.basename(path)}: {len(entries)} strings; DGROUP {g.dseg:04X}, its data to {g.bss:04X}h, '
              f'BSS to {g.end:04X}h']
    # Every line is looked up in the game as it was, before any is written: a translation that
    # is another line's English (QUIT -> NO, then NO -> X) must not be found and replaced again.
    writes, moves, done = [], [], {}                  # (offset, length, text); (offset, text, refs)
    for n, key, new in entries:
        what = f'line {n}' + (f' (@{key:04X})' if isinstance(key, int) else f' ({key.decode("latin-1")[:40]})')
        offs = g.find(key)
        if not offs:
            report.append(f'{what}: not in the game (the text must be a whole string, exactly)')
            continue
        for off in offs:
            if off in done:
                report.append(f'{what} at {off:04X}: already translated by line {done[off]}, whose text stays')
                continue
            done[off] = n
            old = len(bytes(mem[dg + off:dg + g.bss]).split(b'\0')[0])
            if len(new) <= old:
                writes.append((off, old, new))
                report.append(f'{what} at {off:04X}: in place')
                continue
            found, doubts = g.refs(off, starts)
            if not found:
                report.append(f'{what} at {off:04X}: {len(new)} bytes for {old}, LEFT IN ENGLISH: '
                              + ('; '.join(doubts) if doubts else 'nothing found pointing at it'))
                continue
            moves.append((off, new, found))
            report.append(f'{what} at {off:04X}: {len(new)} bytes for {old}, moved; '
                          + ', '.join(f'{k} {lin:05X}' for k, lin in found)
                          + (f' ({"; ".join(doubts)})' if doubts else ''))
    kept = len(writes)
    need = sum(len(new) + 1 for _, new, _ in moves)
    need = (need + 15) & ~15
    if need > g.room():
        raise StringsError(f'the longer strings need {need} bytes, but the game has room for only {g.room()}')
    for off, old, new in writes:
        mem[dg + off:dg + off + old + 1] = new + b'\0' * (old + 1 - len(new))
    at = g.end
    for off, new, found in moves:
        mem[dg + at:dg + at + len(new) + 1] = new + b'\0'
        for _, lin in found:
            struct.pack_into('<H', mem, lin, at)
        at += len(new) + 1
    if need:
        new_end = g.end + need
        struct.pack_into('<H', mem, g.end_imm, new_end)
        for o in g.end_words:
            struct.pack_into('<H', mem, dg + o, new_end)
        report.append(f'DGROUP grown by {need} bytes (BSS end {g.end:04X}h -> {new_end:04X}h; the far heap is that much smaller)')
    report.append(f'{kept} in place, {len(moves)} moved')
    # Both files whole or not at all: the layout's "strings" is what stops a second run moving the
    # strings again, so it goes in the moment after the image does.
    lay = dict(g.img.layout, strings=dict(file=os.path.basename(path), in_place=kept, moved=len(moves), grown=need))
    image, layout = os.path.join(build, 'image.bin'), os.path.join(build, 'layout.json')
    with open(image + '.new', 'wb') as f:
        f.write(mem)
    with open(layout + '.new', 'w') as f:
        json.dump(lay, f, indent=1)
    os.replace(image + '.new', image)
    os.replace(layout + '.new', layout)
    with open(os.path.join(build, 'strings.log'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(report) + '\n')
    return report


def check(build):
    """What every string of the game would take to grow: how many could, and how."""
    g = Game(build)
    starts = g.starts()
    kinds, left = {}, []
    for off in sorted(starts):
        if off < 0x40 or g.mem[g.dg + off] >= 0x7F:
            continue
        s = bytes(g.mem[g.dg + off:g.dg + g.bss]).split(b'\0')[0]
        if len(s) < 3 or not all(0x20 <= c < 0x7F for c in s):
            continue
        found, doubts = g.refs(off, starts)
        k = '+'.join(sorted({k for k, _ in found})) or 'none'
        kinds[k] = kinds.get(k, 0) + 1
        if k == 'none':
            left.append(f'  {off:04X} {s[:50].decode("latin-1")}')
    print(f'{build}: DGROUP {g.dseg:04X}, data to {g.bss:04X}h, BSS to {g.end:04X}h, room to grow {g.room()} bytes')
    print('  strings by what points at them:', ', '.join(f'{k} {v}' for k, v in sorted(kinds.items())))
    print('  could not grow:')
    print('\n'.join(left))
    return kinds


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('build', help='the build folder, after tools/find_funcs.py')
    ap.add_argument('file', nargs='?', help=f'the translation ({FILE_NAME} beside the game\'s DSUN.EXE)')
    ap.add_argument('--check', action='store_true', help='say what each of the game\'s strings would take to grow')
    a = ap.parse_args(argv)
    try:
        if a.check:
            check(a.build)
            return 0
        if not a.file:
            ap.error('give the translation\'s file, or --check')
        report = apply(a.build, a.file)
    except StringsError as e:
        sys.exit(f'game_strings: {e}')
    print('\n'.join(report[:1] + report[-2:]))
    return 0


if __name__ == '__main__':
    sys.exit(main())
