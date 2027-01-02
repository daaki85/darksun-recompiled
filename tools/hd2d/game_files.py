"""The original files of Dark Sun: Shattered Lands and Wake of the Ravager, read straight from the player's own folder.

Nothing but numpy is needed. use(folder) opens a game; which of the two it is shows by its files. All numbers in the files are
little-endian. What the cutter asks for:

  GFF container   +12 u32 where the directory is; in it, at +8, u16 kinds of chunks; each kind: 4 letters, u32 how many, and for each u32 id,
                  offset, size. With the count's top bit set: u32 (all), u32 number of a GFFI chunk with the places, u32 runs of (first id, how many)
  pictures        BMP, TILE, WALL: u32 size, u16 frames, u32 offset of each; a frame: u16 width, height, then one of two packings (unpack)
  RGNxx.GFF       an area: RMAP or MAP (128 by 98 tile numbers), GMAP (a byte a cell: 0-4 which wall picture (Shattered Lands only),
                  40h nobody walks here, 80h nobody sees through, 20h somebody stands there), ETAB (8 bytes an object: i16 x, y, i8 lift, u8 flags,
                  i16 object, negative in Shattered Lands; flag 80h mirrored), TILE; in the sequel also PAL
  OJFF            an object: u16 flags, i16 anchor x, y, u16 x, y, z, number, picture, movements
  SCMD            how a picture moves, by the object's number for it (in the sequel the picture's own): 36 u16 first steps, then 8 bytes a step: frame, ticks, flags, i8 dx, dy, anchor x, y
  RDFF            what an object is in the rules; only whether it is a creature counts here
  PAL             256 colors of three 6-bit values
  RDAT            an area's two own ranges of turning colors (Shattered Lands)
The packings were checked against runtime/picture_unpack.h of Dark Sun Recompiled (MIT)."""
import struct, os, re
from collections import namedtuple
import numpy as np

W, H = 128, 98                                  # an area, in cells of 16 dots
Placement = namedtuple('Placement', 'x y z flags object_id mirrored')
Area = namedtuple('Area', 'id ground cells placements')
u16 = lambda b, o: b[o] | b[o+1] << 8
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]


class Gff:
    def __init__(s, path):
        with open(path, 'rb') as f: s.b = f.read()
        b = s.b; s.at = {}; s.asked = set(); later = []          # (ASKED: what has been read of it, for make_areas.py)
        if b[:4] != b'GFFI': raise ValueError(f'{os.path.basename(path)} is not one of the games\' files')
        p = u32(b, 12) + 8; kinds = u16(b, p); p += 2
        for _ in range(kinds):
            kind = b[p:p+4].decode('latin1'); n = u32(b, p+4); p += 8
            if n >> 31:
                place, runs = struct.unpack_from('<II', b, p+4); p += 12
                later.append((kind, place, [struct.unpack_from('<II', b, p + 8*i) for i in range(runs)])); p += 8*runs
            else:
                for i in range(n & 0x7FFFFFFF): k, o, size = struct.unpack_from('<III', b, p); s.at[kind, k] = o, size; p += 12
        for kind, place, runs in later:
            t = s.at[('GFFI', place)][0] + 4
            for first, n in runs:
                for i in range(n): s.at[kind, first + i] = struct.unpack_from('<II', b, t); t += 8
    def get(s, kind, k):
        s.asked.add((kind, k))
        if (kind, k) not in s.at: return None
        o, n = s.at[kind, k]; return s.b[o:o+n]
    def ids(s, kind): s.asked.add((kind, None)); return sorted(k for t, k in s.at if t == kind)


def unpack(chunk, frame):
    """A frame as rows of palette numbers (0: nothing there), or None."""
    b = chunk; o = u32(b, 6 + 4*frame)
    if o + 5 > len(b): return None
    w, h = u16(b, o), u16(b, o+2)
    if not w or not h: return None
    out = np.zeros(w*h, np.uint8)
    if b[o+4] != 0xFF:                          # runs: for each row with dots its number, then its pieces
        p = o + 4
        while p < len(b) and b[p] != 0xFF:
            row = b[p]*w; p += 1
            if row >= w*h: return None
            last = 0
            while not last & 0x80:
                last = b[p+1]; x = b[p] | (last & 1) << 8; end = p + 4 + b[p+3]; p += 4
                while p < end:
                    n = (b[p] >> 1) + 1
                    if b[p] & 1: out[row+x:row+x+n] = b[p+1]; p += 2
                    else: out[row+x:row+x+n] = np.frombuffer(b, np.uint8, n, p+1); p += 1 + n
                    x += n
        return out.reshape(h, w)
    kind = b[o+5:o+9]                           # codes of so many bits, each a place in the frame's own list of colors
    if kind not in (b'PLAN', b'PLNR'): return out.reshape(h, w)         # (runs with no row at all: an empty picture)
    bits = b[o+9]
    if kind == b'PLAN' and not bits: return out.reshape(h, w)
    if not 0 < bits <= 8: return None
    first = o + 10 + (1 << bits); colors = np.frombuffer(b, np.uint8, 1 << bits, o+10)
    need = w*h*bits + 7 >> 3
    if first + (need if kind == b'PLAN' else 1) > len(b): return None
    if kind == b'PLAN':
        d = np.unpackbits(np.frombuffer(b, np.uint8, need, first))[:w*h*bits].reshape(-1, bits)
        return colors[(d << np.arange(bits-1, -1, -1, dtype=np.uint8)).sum(1).astype(int)].reshape(h, w)
    d = np.unpackbits(np.frombuffer(b, np.uint8, min(len(b) - first, 2*need + 2), first)); d = d[:len(d)//bits*bits].reshape(-1, bits)
    codes = (d.astype(np.uint16) << np.arange(bits-1, -1, -1, dtype=np.uint16)).sum(1).tolist()
    seq = []; i = 0; last = 0                   # (a 0 and a number: the last color that many and two times more; two 0s: color 0)
    while len(seq) < w*h and i < len(codes):
        c = codes[i]; i += 1
        if c: last = c; seq.append(c)
        elif i == len(codes): return None
        else:
            n = codes[i]; i += 1
            if n: seq.extend([last]*(n+2))
            else: last = 0; seq.append(0)
    return colors[np.array(seq[:w*h])].reshape(h, w) if len(seq) >= w*h else None


class Game:
    """FOLDER: the game's. MOD: the Obsidian Edition's dos folder, or None: a file of the same name there comes first (the sequel's have a 2 at the end)."""
    def __init__(s, folder, mod=None):
        s.folder = folder; s.mod = mod; names = {n.upper(): os.path.join(folder, n) for n in os.listdir(folder)}; s.names = names
        s.sequel = 'OBJEX.GFF' in names
        if not s.sequel and 'SEGOBJEX.GFF' not in names: raise ValueError(f'{folder} holds neither game')
        for n in os.listdir(mod) if mod else ():
            end = '2.GFF' if s.sequel else '.GFF'; n_ = n.upper(); name = n_[:-len(end)] + '.GFF'
            if s.sequel: name = {'GPLDAT.GFF': 'GPLDATA.GFF', 'RESOURC.GFF': 'RESOURCE.GFF'}.get(name, name)      # (eight letters and no more)
            if n_.endswith(end) and (name in names or re.fullmatch(r'RGN[0-9A-F]{3}\.GFF' if s.sequel else r'RGN[0-9A-F]{2}\.GFF', name)): names[name] = os.path.join(mod, n)
        s.objects = s.open('OBJEX.GFF' if s.sequel else 'SEGOBJEX.GFF')
        s.more = None if s.sequel else s.open('GPLDATA.GFF'); s.rest = None if s.sequel else s.open('RESOURCE.GFF')
        s.afresh()
    def afresh(s):
        """Forgets the last area, and what was asked of the files for it."""
        s._area = {}; s._frames = {}
        for g in s.shared(): g.asked = set()
    def shared(s): return [g for g in (s.objects, s.more, s.rest) if g]
    def asked(s): return [(g.name, g) for g in s.shared() + list(s._area.values())]
    def open(s, name): g = Gff(s.names[name]); g.name = name; return g
    def area_numbers(s):
        """(Limbo, FFh, holds what is nowhere.)"""
        return sorted(n for n in (int(k[3:-4], 16) for k in s.names if k.startswith('RGN') and k.endswith('.GFF')) if n != 255)
    def file(s, n):
        if n not in s._area: s._area[n] = s.open(f'RGN{n:03X}.GFF' if s.sequel else f'RGN{n:02X}.GFF')
        return s._area[n]
    def area(s, n):
        g = s.file(n); n = g.ids('GMAP')[0]; grid = lambda k: np.frombuffer(g.get(k, n), np.uint8).reshape(H, W)
        e = g.get('ETAB', n); rows = [struct.unpack_from('<hhbBh', e, 8*i) for i in range(len(e)//8)]
        return Area(n, grid('MAP ' if s.sequel else 'RMAP'), grid('GMAP'), [Placement(x, y, z, f, abs(o), f >> 7) for x, y, z, f, o in rows])
    def palette(s, n): return np.minimum(np.frombuffer(s.file(n).get('PAL ', s.file(n).ids('PAL ')[0]) if s.sequel else s.more.get('PAL ', n), np.uint8).astype(int)*4, 255).astype(np.uint8).reshape(256, 3)
    def object(s, k):
        """(anchor x, anchor y, picture, movements, the field behind the picture), or None."""
        b = s.objects.get('OJFF', k); return None if b is None else struct.unpack_from('<2h', b, 2) + (u16(b, 12), u16(b, 12 if s.sequel else 14), u16(b, 14))
    def is_creature(s, k):
        b = s.objects.get('RDFF', k); return b is not None and u16(b, 2) == 2 and b[10 + u16(b, 8)] != 0xFF     # (its first record is one who can fight, and there is a second)
    def chunk(s, key):
        kind, *k = key
        if kind == 'tile': return s.file(k[0]).get('TILE', k[1])
        if kind == 'wall': return s.more.get('WALL', k[0])
        b = s.objects.get('BMP ', k[0]); return b if b is not None or s.rest is None else s.rest.get('BMP ', k[0])
    def frames(s, key): b = s.chunk(key); return 0 if b is None else u16(b, 4)
    def size(s, key, f=0):
        b = s.chunk(key); return None if b is None else struct.unpack_from('<HH', b, u32(b, 6 + 4*f))
    def frame(s, key, f=0):
        if (key, f) not in s._frames:
            b = s.chunk(key); s._frames[key, f] = None if b is None or f >= u16(b, 4) else unpack(b, f)
        return s._frames[key, f]
    def movements(s, n):
        b = s.objects.get('SCMD', n)
        return None if b is None else (list(struct.unpack_from('<36H', b, 0)), [struct.unpack_from('<BBBbbbb', b, 72 + 8*i) for i in range((len(b)-72)//8)])
    def turning(s, n):
        """The ranges of colors that turn: (first, how many, ticks)."""
        if s.sequel: return [[1, 5, 1], [6, 5, 1], [11, 5, 1], [16, 8, 1], [24, 8, 1]]
        b = s.rest.get('RDAT', n); return [[1, 5, 2], [6, 5, 2], [11, 5, 1], [240, 9, 2]] + [[b[o], b[o+1], b[o+2]//10] for o in (0, 3)]
