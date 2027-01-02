"""What the cutter asks of the game it is cutting: one place, so that every step names a picture, a layer or an object the same way."""
import os
import numpy as np
import game_files

HERE = os.path.dirname(os.path.abspath(__file__))
game = None
_areas = {}
def use(folder, mod=None):
    global game
    game = folder if isinstance(folder, game_files.Game) else game_files.Game(folder, mod); _areas.clear(); return game
def afresh(): _areas.clear(); game.afresh()
def area(r):
    if r not in _areas: _areas[r] = game.area(r)
    return _areas[r]

def key_of(name): kind, *k = name.split('/'); return (kind,) + tuple(int(v) for v in k)        # 'bmp/12', 'tile/41/7', 'wall/4103'
def fr(name, f=0): return game.frame(key_of(name), f)
def frames(name): return game.frames(key_of(name))
def pal(name): return game.palette(key_of(name)[1])
def layer(r, l):
    c = area(r).cells
    return area(r).ground if l == 'ground' else c & 31 if l == 'wall' else (c >> 6 & 1 | c >> 6 & 2 | c >> 3 & 4)       # (collision: 1 nobody walks, 2 nobody sees through, 4 somebody there)
def tiles(r): return {t: f'tile/{r}/{t}' for t in game.file(r).ids('TILE')}
def walls(r): return {i: f'wall/{r*100 + i - 1}' for i in np.unique(layer(r, 'wall')).tolist() if i}
def objs(r):
    """(x, y, lift, mirrored, object, picture, anchor x, anchor y, 0, kind), from the back to the front."""
    out = []
    for p in area(r).placements:
        o = game.object(p.object_id)
        if o and o[2] and 0 <= p.x < 2048 and 0 <= p.y < 1568: out.append((p.x, p.y, p.z, p.mirrored, p.object_id, f'bmp/{o[2]}', o[0], o[1], 0, 'creature' if game.is_creature(p.object_id) else 'thing'))
    return sorted(out, key=lambda q: (q[1], q[0], q[2]))
def script(oid):
    """The object's movements: (first steps, steps), or None."""
    o = game.object(oid); return game.movements(o[3]) if o and o[3] else None
def flat(r):
    """The area's ground, painted whole."""
    c=np.zeros((98*16,128*16),np.uint8); g=layer(r,'ground');t=tiles(r)
    for y in range(98):
        for x in range(128):
            f=fr(t[g[y,x]]) if g[y,x] in t else None
            if f is not None: c[y*16:y*16+16,x*16:x*16+16]=f[:16,:16]
    return c
def cycles(r): return game.turning(r)
