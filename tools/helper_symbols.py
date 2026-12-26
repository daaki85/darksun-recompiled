#!/usr/bin/env python3
"""Where the mod's helper (DSCLOG.EXE, or Wake of the Ravager's DSCLOG2.EXE) keeps the routines
the image builder has to know about, found by assembling its source with nasm and reading nasm's
map file, so a new version of the helper moves nothing out from under us.

    python3 tools/helper_symbols.py <mod>/obsidian-edition/dos/dsclog.asm [DSCLOG.EXE]

The symbols: kit_is_b, cr_is and cb_is (called as `call X / db ARG`; cr_is's own call to
kit_is_b, the one before cr_is_back, has no argument), seg_space (where SEG_MOVE's copies of two
of the game's segments go). DSCLOG2 has no cb_is and no SEG_MOVE: what a helper lacks is left
out, and the caller asks only for what that helper must have (`needed`).

Offsets are into the helper's image (the EXE less its MZ header: what DOS loads at the load
segment's offset 0). The map gives each label's place in the file ("Real"), right whatever
section the label is in: the helpers are built of sections that each start their labels at 0
(DSCLOG's image and tail; DSCLOG2's image, tail and install), and their routines shared since
the mod's code audit come from macros in shared_routines.inc, which a listing shows under
`<1>` marks (the listing this read before, 2026-11-28, found none of them and the image builder
fell back to helper 2.5.0's table without a word). Without nasm, or with an assembly that does
not match the EXE, the result is None and the caller falls back to its built-in table.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile
import time

NEEDED = ('kit_is_b', 'cr_is', 'cr_is_back', 'cb_is', 'seg_space')   # (DSCLOG's)
NEEDED_RAVAGER = ('kit_is_b', 'cr_is', 'cr_is_back')                  # (DSCLOG2's)
OPTIONAL = ('cb_is', 'seg_space')


def assemble(asm_path):
    """(nasm's map file, the assembled bytes), or (None, None): no nasm, or it fails."""
    with tempfile.TemporaryDirectory() as d:
        mp, out = os.path.join(d, 'a.map'), os.path.join(d, 'a.bin')
        try:
            start = time.perf_counter()
            r = subprocess.run(['nasm', '--before', f'[map all {mp}]', '-f', 'bin', '-o', out,
                                os.path.basename(asm_path)],
                               cwd=os.path.dirname(os.path.abspath(asm_path)), capture_output=True, text=True)
            if os.environ.get('DS_NASM_TIMES'):
                with open(os.environ['DS_NASM_TIMES'], 'a') as times:
                    print(time.perf_counter() - start, file=times)
        except FileNotFoundError:
            return None, None
        if r.returncode != 0 or not os.path.exists(mp):
            return None, None
        return open(mp, encoding='latin-1').read(), open(out, 'rb').read()


def symbols(asm_path, exe_path=None, needed=NEEDED, extra=(), assembled=None):
    """{symbol: image offset} for the symbols of NEEDED, OPTIONAL and extra the helper has, or
    None when one of NEEDED is missing. With exe_path, the assembled bytes must equal the EXE (the
    source and the EXE belong together)."""
    text, image = assembled if assembled is not None else assemble(asm_path)
    if text is None:
        return None
    if exe_path and image != open(exe_path, 'rb').read():
        return None
    if image[:2] != b'MZ':
        return None
    hdr = struct.unpack_from('<H', image, 8)[0] * 16
    want = set(needed) | set(OPTIONAL) | set(extra)
    found = {}
    # "-- Symbols --" lines: `Real  Virtual  Name` (hex, the file's place first)
    for m in re.finditer(r'^\s*([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+(\w+)\s*$', text, re.M):
        name = m.group(3)
        if name in want and name not in found:
            found[name] = int(m.group(1), 16) - hdr
    return found if all(s in found for s in needed) else None


def sections(asm_path, exe_path=None, assembled=None):
    """{section name: (image offset, length)} of the helper's sections from nasm's map (its MZ header
    left out): DSCLOG's image and tail, DSCLOG2's image, tail, tailz (the tail's buffers, in the
    tail's segment) and install. The tail holds code too (TAIL_CALL's, PL_CALL's routines, run with
    CS the tail's segment). None without nasm or with an EXE that does not match."""
    text, image = assembled if assembled is not None else assemble(asm_path)
    if text is None or (exe_path and image != open(exe_path, 'rb').read()):
        return None
    hdr = struct.unpack_from('<H', image, 8)[0] * 16
    out = {}
    for m in re.finditer(r'^\s*[0-9A-Fa-f]+\s+([0-9A-Fa-f]+)\s+[0-9A-Fa-f]+\s+([0-9A-Fa-f]+)\s+progbits\s+(\S+)\s*$', text, re.M):
        start, length, name = int(m.group(1), 16), int(m.group(2), 16), m.group(3)
        if name not in ('.text', 'mz') and length:
            out[name] = (start - hdr, length)
    return out


# Tables of the game's code words the helper rewrites at run time, (start label, end label), each
# entry `dw segment, offset` relative to the game's load segment: DSCLOG2's WW_SETUP points 7 of
# the game's `mov ax, <segment>`, and the overlays' selector 3D0h in the segment table, at its own
# copy of the areas' table (Whirlwind's). The lifter bakes immediates into the C, and the image
# builder the overlays' selectors, so tools/build_image.py lists both for reading at run time.
CODE_REFS = (('ww_refs', 'ww_refs_end'),)


def code_refs(asm_path, exe_path, assembled=None):
    """[(segment, offset)] of the game's words the helper's CODE_REFS tables rewrite, relative
    to the game's load segment; [] for a helper with none, None without nasm or with an EXE that
    does not match."""
    names = [n for pair in CODE_REFS for n in pair]
    syms = symbols(asm_path, exe_path, needed=(), extra=names, assembled=assembled)
    if syms is None:
        return None
    exe = open(exe_path, 'rb').read()
    hdr = struct.unpack_from('<H', exe, 8)[0] * 16
    out = []
    for start, end in CODE_REFS:
        if start in syms and end in syms:
            for at in range(syms[start], syms[end], 4):
                out.append(struct.unpack_from('<HH', exe, hdr + at))
    return out


def moved_selectors(asm_path):
    """The overlay selectors the helper's source names (`SEL_<name> equ 0x...`: DSCLOG's SEG_MOVE moves
    the segments of 3A8h, 3B8h and 3C0h into its own memory and rewrites their segment-table words at
    start-up, and checks 3B0h's). The image builder has the overlays read each of these selectors'
    segments from the segment table at run time, as the overlay manager would have fixed them up."""
    out = set()
    folder = os.path.dirname(os.path.abspath(asm_path))
    files = [os.path.basename(asm_path)]
    for f in files:
        text = open(os.path.join(folder, f), encoding='latin-1').read()
        for inc in re.findall(r'^\s*%include\s+"([^"]+)"', text, re.M):
            if inc not in files and os.path.exists(os.path.join(folder, inc)):
                files.append(inc)
        out |= {int(v, 16) for v in re.findall(r'^SEL_\w+\s+equ\s+0x([0-9A-Fa-f]+)', text, re.M)}
    return out


def equs(asm_path, names):
    """{name: value} of the helper's `NAME equ <number>` lines (hex 0x.., or decimal) for the names
    asked, in the source and the files it includes; the first of each name. A name whose value is
    an expression (`FAR_PANEL equ FAR_RING + ...`) is left out."""
    want, out = set(names), {}
    folder = os.path.dirname(os.path.abspath(asm_path))
    files = [os.path.basename(asm_path)]
    for f in files:
        text = open(os.path.join(folder, f), encoding='latin-1').read()
        for inc in re.findall(r'^\s*%include\s+"([^"]+)"', text, re.M):
            if inc not in files and os.path.exists(os.path.join(folder, inc)):
                files.append(inc)
        for m in re.finditer(r'^(\w+)\s+equ\s+(0x[0-9A-Fa-f]+|\d+)\s*(?:;.*)?$', text, re.M):
            if m.group(1) in want and m.group(1) not in out:
                out[m.group(1)] = int(m.group(2), 0)
    return out


CODE_RE = re.compile(r'^([A-Za-z_][\w]*):\s*(?:;.*)?$')
GLOBAL_RE = re.compile(r'^([A-Za-z_]\w*):')
STORED_RE = re.compile(r'^mov\s+word\s+\[(?:cs|gs):\w+\]\s*,\s*(\.?[A-Za-z_][\w.]*)\s*$', re.I)
DATA_WORDS = ('db', 'dw', 'dd', 'dq', 'times', 'resb', 'resw', 'resd', 'equ', 'incbin', 'align', '%')
DATA_DECLARED = ('db', 'dw', 'dd', 'dq', 'times', 'resb', 'resw', 'resd', 'incbin')


def data_labels(asm_path):
    """The labels that name data (`site_table:` over its `dw`s, `tail_sig db`), in the source and the files
    it includes. Read as code, a table is another run of nonsense in every release, since its words move."""
    folder = os.path.dirname(os.path.abspath(asm_path))
    files, out = [os.path.basename(asm_path)], set()
    for f in files:
        text = open(os.path.join(folder, f), encoding='latin-1').read()
        files += [i for i in dict.fromkeys(re.findall(r'^\s*%include\s+"([^"]+)"', text, re.M)) if i not in files]
        pending = None
        for line in text.split('\n'):
            body = line.split(';', 1)[0].strip()
            if not body:
                continue
            m = re.match(r'([A-Za-z_]\w*):?\s+(\w+)', body)
            if m and m.group(2).lower() in DATA_DECLARED:
                out.add(m.group(1))
            elif pending and body.split()[0].lower() in DATA_DECLARED:
                out.add(pending)
            m = CODE_RE.match(line.strip())
            pending = m.group(1) if m else None
    return out


def code_labels(asm_path, exe_path=None):
    """The image offsets of the helper's routines in the code that stays (its segment and its tail):
    every label of its own line, outside a macro's definition, whose next line is an instruction
    (not data), in the source and the files it includes. For a helper whose install calls its
    routines through a segment worked out at run time (DSCLOG2), and whose handlers the install
    puts in the vectors, where the finder cannot follow: the image builder's seeds, so a first
    build need not find each one by a run. None without nasm or with an EXE that does not match."""
    text, image = assemble(asm_path)
    if text is None or (exe_path and image != open(exe_path, 'rb').read()):
        return None
    hdr = struct.unpack_from('<H', image, 8)[0] * 16
    places = {}
    for m in re.finditer(r'^\s*([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([\w.]+)\s*$', text, re.M):
        places.setdefault(m.group(3), int(m.group(1), 16) - hdr)
    secs = sections(asm_path, assembled=(text, image))
    if not secs or 'image' not in secs:
        return None
    kept = [secs[k] for k in ('image', 'tail') if k in secs]       # (the code that stays: the segment and the tail's)
    names = []
    stored = []
    folder = os.path.dirname(os.path.abspath(asm_path))
    files = [os.path.basename(asm_path)]
    for f in files:
        lines = open(os.path.join(folder, f), encoding='latin-1').read().split('\n')
        for inc in re.findall(r'^\s*%include\s+"([^"]+)"', '\n'.join(lines), re.M):
            if inc not in files:
                files.append(inc)
        pending = None
        owner = None                # (the global label a local one belongs to)
        for line in lines:
            body = line.split(';', 1)[0].strip()
            if not body:
                continue
            g = GLOBAL_RE.match(body)
            if g:
                owner = g.group(1)
            # a routine whose address is stored for a later call (`mov word [cs:we_visit], .item`:
            # WORN_ALL's visit; the finder sees the store, not the call through it)
            r = STORED_RE.search(body)
            if r and owner:
                stored.append(owner + r.group(1) if r.group(1).startswith('.') else r.group(1))
            m = CODE_RE.match(line.strip())
            if m:
                pending = m.group(1)
                continue
            if pending:
                words = body.lower().split()
                word = words[0]
                # NASM also accepts named data without a colon: tail_sig db, lbl_slots times,
                # and RESIDENT_PARAS equ all follow standalone labels in the helpers.
                if len(words) > 1 and words[1] in DATA_WORDS:
                    pending = None
                    continue
                if not word.startswith(DATA_WORDS) and not word.endswith(':') and not word.startswith('.'):
                    names.append(pending)
                pending = None
    # (a stored local label is a routine; a stored global one only when it is code: a text's
    # label is stored the same way, `mov word [cs:show_text], look_full`)
    names += [n for n in stored if '.' in n or n in names]
    out = {places[n] for n in names if n in places and any(a <= places[n] < a + l for a, l in kept)}
    out |= set(far_game_returns(image[hdr:], places, secs))
    out |= set(seg_near_returns(image[hdr:], secs))
    out |= set(tail_routines(image[hdr:], places, secs))
    return sorted(out)


def far_game_returns(body, places, secs):
    """The ways back of DSCLOG's GAME_FAR sites (`push cs / call far_game / dw SEG, OFF`, th_far's
    too): FAR_GAME RETFs to the game's routine, which returns past the two words, so the code there
    is reached by no call the finder follows. Found in the assembled segment by the call's bytes
    (0Eh E8h and a rel16 to far_game), each site's address + 8. A rest's pass (RP_PASS's two
    th_far, 2026-11-30) was the first a convergence run never reached."""
    if 'far_game' not in places or 'image' not in secs:
        return []
    a, l = secs['image']
    fg = places['far_game'] - a
    out = []
    for p in range(a, a + l - 8):
        if body[p] == 0x0E and body[p + 1] == 0xE8 and \
                (p - a + 4 + struct.unpack_from('<h', body, p + 2)[0]) & 0xFFFF == fg:
            out.append(p + 8)
    return out


def seg_near_returns(body, secs):
    """The ways back of DSCLOG's SEG_NEAR sites (`push cs / push BACK / push gs / push ROUTINE / retf`,
    BACK the next instruction): the tail's code runs a routine of the helper's segment, which comes
    back by a RETF, so the code from there on is reached by no call the finder follows. Found in the
    assembled tail by the bytes, the pushed word the site's own offset + 10."""
    if 'tail' not in secs:
        return []
    a, l = secs['tail']
    return [p + 10 for p in range(a, a + l - 10)
            if body[p:p + 2] == b'\x0E\x68' and body[p + 4:p + 7] == b'\x0F\xA8\x68' and body[p + 9] == 0xCB
            and struct.unpack_from('<H', body, p + 2)[0] == p - a + 10]


def tail_routines(body, places, secs):
    """The tail's routines the segment's code names where it calls them, by the tail's offset: DSCLOG's `mov ax, X /
    call tail_call` and `call tail_go / dw X`, DSCLOG2's `push word X / call tail_call` (or `jmp tail_site`). The call goes
    through a word worked out at run time, and a label a macro makes (SHAPE_ENTRY's SHAPE_ALL_FAR, 2026-12-26: Wake's
    fight that ended with a druid still a beast) is none of the labels read from the source."""
    if 'tail' not in secs or 'image' not in secs:
        return []
    a, l = secs['image']
    tail, size = secs['tail']
    ways = {places[n] - a: n for n in ('tail_call', 'tail_site', 'tail_go') if n in places}
    out = set()
    for p in range(a, a + l - 5):
        if body[p] not in (0xE8, 0xE9):
            continue
        way = ways.get((p - a + 3 + struct.unpack_from('<h', body, p + 1)[0]) & 0xFFFF)
        if way == 'tail_go':
            at = p + 3
        elif way and p - 3 >= a and body[p - 3] in (0x68, 0xB8):        # (push word X, mov ax, X)
            at = p - 2
        else:
            continue
        x, = struct.unpack_from('<H', body, at)
        if x < size:
            out.add(tail + x)
    return sorted(out)


if __name__ == '__main__':
    asm = sys.argv[1]
    need = NEEDED_RAVAGER if os.path.basename(asm).lower() == 'dsclog2.asm' else NEEDED
    syms = symbols(asm, sys.argv[2] if len(sys.argv) > 2 else None, need)
    if not syms:
        sys.exit('no symbols (nasm missing, or the assembly does not match the EXE)')
    for k, v in syms.items():
        print(f'{k:12} {v:04X}')
