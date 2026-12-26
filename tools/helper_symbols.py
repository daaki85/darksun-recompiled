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


def run_nasm(asm_path, folder):
    """nasm's run on asm_path, its map, its bytes and its listing left in folder as a.map, a.bin and a.lst; None with no nasm."""
    mp, out, lst = (os.path.join(folder, 'a.' + end) for end in ('map', 'bin', 'lst'))
    try:
        return subprocess.run(['nasm', '--before', f'[map all {mp}]', '-f', 'bin', '-l', lst, '-o', out,
                               os.path.basename(asm_path)],
                              cwd=os.path.dirname(os.path.abspath(asm_path)), capture_output=True, text=True)
    except FileNotFoundError:
        return None


def assemble_listed(asm_path):
    """(nasm's map file, the assembled bytes, its listing), or three Nones: no nasm, or it fails."""
    with tempfile.TemporaryDirectory() as d:
        start = time.perf_counter()
        r = run_nasm(asm_path, d)
        if r is None:
            return None, None, None
        if os.environ.get('DS_NASM_TIMES'):
            with open(os.environ['DS_NASM_TIMES'], 'a') as times:
                print(time.perf_counter() - start, file=times)
        mp, out, lst = (os.path.join(d, 'a.' + end) for end in ('map', 'bin', 'lst'))
        if r.returncode != 0 or not os.path.exists(mp):
            return None, None, None
        return open(mp, encoding='latin-1').read(), open(out, 'rb').read(), open(lst, encoding='latin-1').read()


def why_not_read(asm_path, exe_path=None):
    """Why this module gave None for a helper, in a few words for the build's message: nasm's own first error, with its
    version, when it has one (issue 405: "nasm is needed" was said of a nasm too old for the source)."""
    if not os.path.exists(asm_path):
        return 'the mod\'s source is not beside its helper'
    with tempfile.TemporaryDirectory() as d:
        r = run_nasm(asm_path, d)
        if r is None:
            return 'nasm was not found'
        if r.returncode != 0:
            version = subprocess.run(['nasm', '-v'], capture_output=True, text=True).stdout
            found = re.search(r'version (\S+)', version)
            errors = [line for line in r.stderr.splitlines() if 'error' in line or 'fatal' in line]
            return f'nasm {found.group(1) if found else ""} stopped: {errors[0] if errors else r.stderr.strip()[:200]}'
        with open(os.path.join(d, 'a.bin'), 'rb') as f:
            image = f.read()
    if exe_path:
        with open(exe_path, 'rb') as f:
            if f.read() != image:
                return f'the source does not assemble to {os.path.basename(exe_path)}'
    return 'a routine the build needs is missing from the source'


def assemble(asm_path):
    """(nasm's map file, the assembled bytes), or (None, None): no nasm, or it fails."""
    return assemble_listed(asm_path)[:2]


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
DATA_DECLARED = ('db', 'dw', 'dd', 'dq', 'times', 'resb', 'resw', 'resd', 'incbin')

# A listing's line with bytes: its number, their place in the section, the bytes (a run as `00<rep 4h>`), a macro's
# level, the source.
LISTED_RE = re.compile(r'^\s*\d+ ([0-9A-F]{8}) ((?:[0-9A-F\[\]()-]|<\w+ [^>]*>)+)\s*(?:<\d+>)?\s*(.*)$')
SECTION_RE = re.compile(r'^\s*\d+\s+(?:<\d+>)?\s*\[?(section|segment|absolute)\s+([^\s\]]+)', re.I)


def instructions(listing, secs):
    """The image offsets where nasm's listing has an instruction begin, macros written out: a table is none, whatever its
    bytes, nor is the middle of an instruction."""
    out, base, joined = set(), None, False
    for line in listing.split('\n'):
        turn = SECTION_RE.match(line)
        if turn:
            base = secs[turn.group(2)][0] if turn.group(1).lower() != 'absolute' and turn.group(2) in secs else None
            continue
        m = LISTED_RE.match(line)
        if not m:
            continue
        at, shown, source = int(m.group(1), 16), m.group(2), m.group(3)
        goes_on, joined = joined, shown.endswith('-')       # (one statement's bytes on two lines)
        if goes_on or base is None:
            continue
        words = re.sub(r'^(?:[\w.$%?@]+:\s*)+', '', source.split(';', 1)[0]).lower().split()
        if words[1:] and words[1] in DATA_DECLARED:         # (a table's name without its colon)
            del words[0]
        if words and words[0] == 'times':                   # (`times 3 nop` is code)
            words = [w for w in words[1:] if w in DATA_DECLARED] or ['nop']
        if not words or words[0] in DATA_DECLARED or words[0] in ('align', 'alignb'):
            continue
        times = re.search(r'<rep ([0-9A-F]+)h>', shown)
        length = len(re.sub(r'<[^>]*>|[^0-9A-F]', '', shown)) // 2
        out.update(base + at + length * i for i in range(int(times.group(1), 16) if times else 1))
    return out


def code_labels(asm_path, exe_path=None):
    """The image offsets of the helper's routines in the code that stays (its segment and its tail):
    every label of its own line, outside a macro's definition, that stands at an instruction in nasm's
    listing (not at data), in the source and the files it includes. For a helper whose install calls its
    routines through a segment worked out at run time (DSCLOG2), and whose handlers the install
    puts in the vectors, where the finder cannot follow: the image builder's seeds, so a first
    build need not find each one by a run. None without nasm or with an EXE that does not match."""
    text, image, listing = assemble_listed(asm_path)
    if text is None or (exe_path and image != open(exe_path, 'rb').read()):
        return None
    hdr = struct.unpack_from('<H', image, 8)[0] * 16
    places = {}
    for m in re.finditer(r'^\s*([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([\w.]+)\s*$', text, re.M):
        places.setdefault(m.group(3), int(m.group(1), 16) - hdr)
    secs = sections(asm_path, assembled=(text, image))
    if not secs or 'image' not in secs:
        return None
    code = instructions(listing, secs)
    if not code:
        return None                                                # (a listing it can't read)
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
        owner = None                # (the global label a local one belongs to)
        for line in lines:
            body = line.split(';', 1)[0].strip()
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
                names.append(m.group(1))
    # (a text's label is stored as a routine's is, `mov word [cs:show_text], look_full`: CODE leaves it out)
    out = {places[n] for n in names + stored if n in places and any(a <= places[n] < a + l for a, l in kept)}
    body = image[hdr:]
    out |= far_game_returns(body, places, secs, code) | seg_near_ends(body, secs, code) | tail_routines(body, places, secs, code)
    return sorted(out & code)


def near_target(body, at, base):
    """Where the near call or jump at AT goes, as an offset in its section (it starts at BASE), or None."""
    if body[at] in (0xE8, 0xE9):
        return (at - base + 3 + struct.unpack_from('<h', body, at + 1)[0]) & 0xFFFF
    if body[at] == 0xEB:
        return (at - base + 2 + struct.unpack_from('<b', body, at + 1)[0]) & 0xFFFF
    return None


def far_game_returns(body, places, secs, code):
    """The ways back of DSCLOG's GAME_FAR sites (`push cs / call far_game / dw SEG, OFF`, th_far's
    too): FAR_GAME RETFs to the game's routine, which returns past the two words, so the code there
    is reached by no call the finder follows. Found among the assembled segment's instructions (CODE),
    each site's address + 8. A rest's pass (RP_PASS's two th_far, 2026-11-30) was the first a
    convergence run never reached."""
    if 'far_game' not in places or 'image' not in secs:
        return set()
    a, l = secs['image']
    return {p + 8 for p in code if a <= p < a + l and body[p] == 0x0E and p + 1 in code and body[p + 1] == 0xE8
            and near_target(body, p + 1, a) == places['far_game'] - a}


def seg_near_ends(body, secs, code):
    """The routine and the way back of each of DSCLOG's SEG_NEAR sites (`push cs / push BACK / push gs /
    push ROUTINE / retf`, BACK the next instruction): the tail's code runs a routine of the helper's
    segment, which comes back by a RETF, so neither is reached by a call the finder follows. Found among
    the assembled tail's instructions (CODE)."""
    if 'tail' not in secs or 'image' not in secs:
        return set()
    a, l = secs['tail']
    out = set()
    for p in code:
        if a <= p < a + l and all(p + n in code for n in (1, 4, 6, 9, 10)) and body[p:p + 2] == b'\x0E\x68' \
                and body[p + 4:p + 7] == b'\x0F\xA8\x68' and body[p + 9] == 0xCB:
            back, = struct.unpack_from('<H', body, p + 2)
            if back == p - a + 10:
                out |= {p + 10, secs['image'][0] + struct.unpack_from('<H', body, p + 7)[0]}
    return out


def tail_routines(body, places, secs, code):
    """The tail's routines the segment's code names where it calls them, by the tail's offset: DSCLOG's `mov ax, X /
    call tail_call` and `call tail_go / dw X`, DSCLOG2's `push word X / call tail_call` (or `jmp tail_site`). The call goes
    through a word worked out at run time, and a label a macro makes (SHAPE_ENTRY's SHAPE_ALL_FAR, 2026-12-26: Wake's
    fight that ended with a druid still a beast) is none of the labels read from the source."""
    if 'tail' not in secs or 'image' not in secs:
        return set()
    a, l = secs['image']
    ways = {places[n] - a: n for n in ('tail_call', 'tail_site', 'tail_go') if n in places}
    out = set()
    for p in code:
        way = ways.get(near_target(body, p, a)) if a <= p < a + l else None
        if way == 'tail_go' and p + 5 <= a + l:
            named = p + 3                                   # (the word after the call)
        elif way in ('tail_call', 'tail_site') and p - 3 in code and body[p - 3] in (0x68, 0xB8):
            named = p - 2                                   # (push word X; mov ax, X)
        else:
            continue
        out.add(secs['tail'][0] + struct.unpack_from('<H', body, named)[0])
    return out


if __name__ == '__main__':
    asm = sys.argv[1]
    need = NEEDED_RAVAGER if os.path.basename(asm).lower() == 'dsclog2.asm' else NEEDED
    syms = symbols(asm, sys.argv[2] if len(sys.argv) > 2 else None, need)
    if not syms:
        sys.exit(f'no symbols: {why_not_read(asm, *sys.argv[2:3])}')
    for k, v in syms.items():
        print(f'{k:12} {v:04X}')
