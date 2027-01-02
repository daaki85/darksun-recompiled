"""One cut area made into the file that runtime/wide_hd2d.c reads (its layout: load() there).

It cuts the walls into pieces that can sink, finds the flames, works out the light that glowing ground throws, and names for
every object's quads the entry of the game's own list (ETAB) they were made from, so the game can say if it still stands there."""
import struct, math
import numpy as np
import source


def entries_of(region):
    """Where each object of the area stands: (object, picture, x, y, left edge, top edge, width, height)."""
    r = []
    for p in source.area(region).placements:
        o = source.game.object(p.object_id) if p.object_id >= 1000 else None
        size = source.game.size(('bmp', o[2])) if o else None
        if size: r.append((p.object_id, o[2], p.x, p.y, p.x - o[0], p.y - o[1] - (p.z & 255)) + size)
    return r


def cut(P, U, N, I, G, sink):
    """The sinking quads, cut where the map's squares of 16 dots meet: there, and only there, the drawing program works out how low a wall is."""
    r = [[], [], [], [], [], []]; at = {}
    def steps(a, b):
        """Where on the way from a to b (x, height, z) a square's edge is crossed."""
        d = 0 if abs(a[0]-b[0]) >= abs(a[2]-b[2]) else 2; l = b[d]-a[d]
        if abs(l) < .01: return [0, 1]
        k = np.arange(math.ceil(min(a[d], b[d])/16), math.floor(max(a[d], b[d])/16) + 1)*16
        return [0] + sorted(float(t) for t in (k-a[d])/l if .01 < t < .99) + [1]
    for q, (p, u, n, i, g, s) in enumerate(zip(P, U, N, I, G, sink)):
        at[q] = len(r[0])
        A, B = (steps(p[0], p[1]), steps(p[1], p[2])) if s else ([0, 1], [0, 1])
        mix = lambda v, s, t: (v[0]*(1-s) + v[1]*s)*(1-t) + (v[3]*(1-s) + v[2]*s)*t
        for a, b in zip(A, A[1:]):
            for c, d in zip(B, B[1:]):
                e = [(a, c), (b, c), (b, d), (a, d)]
                for o, v in zip(r, ([mix(p, *q) for q in e], [mix(u, *q) for q in e], n, i, g, s)): o.append(v)
    return [np.array(x) for x in r] + [at]


def hiding(m, atlas, pal, P, U, I, G, tall=44):
    """The quads in three kinds: what can hide a figure (walls, and things as tall as one), low things, and clouds, which throw no shadow either."""
    low = np.zeros(len(P), bool); mist = low.copy()
    if m['tex'] == 'atlas' and m.get('alpha') and not m.get('sink'):
        who = {}; seen = {}
        for q in np.flatnonzero(I > 0): who.setdefault((int(I[q]), int(G[q]), 0 if G[q] >= 0 else int(P[q, 0, 2])), []).append(q)
        for L in who.values():
            if P[L][:, :, 1].max() - P[L][:, :, 1].min() < tall: low[L] = True
            n = k = pale = 0
            for q in L:
                u = tuple(int(v) for v in (U[q, :, 0].min(), U[q, :, 0].max(), U[q, :, 1].min(), U[q, :, 1].max()))
                if u not in seen: a = np.pad(atlas[u[2]:u[3], u[0]:u[1]] > 0, 1); seen[u] = (int(a.sum()), int((a[:, 1:-1] & ~a[:, :-2] & ~a[:, 2:]).sum()), float(pal[atlas[u[2]:u[3], u[0]:u[1]][a[1:-1, 1:-1]]].min(1).sum()))
                n += seen[u][0]; k += seen[u][1]; pale += seen[u][2]
            if n > 60 and k > n*.15 and pale/n > 130 and source.game.sequel: mist[L] = True                       # every other dot left out: a cloud
    return ~low & ~mist, low & ~mist, mist


def box(a, r):
    for ax in (1, 0):
        q = np.pad(a, [(r, r) if k == ax else (0, 0) for k in range(3)], 'edge'); c = np.cumsum(q, ax); c = np.insert(c, 0, 0, ax); n = a.shape[ax]
        a = (np.take(c, range(2*r+1, 2*r+1+n), ax) - np.take(c, range(n), ax))/(2*r+1)
    return a


def pack(d, region, out):
    entries = entries_of(region); by = {}; sequel = int(source.game.sequel)
    for i, q in enumerate(entries): by.setdefault(q[0], []).append(i)
    tex = d['tex']; pal = d['pal'].astype(float); atlas = tex['atlas']
    names = list(tex)

    meshes = []; unmatched = matched = 0
    for m in d['meshes']:
        if m.get('cls'): continue                         # (only the flat original has these)
        P = np.array(m['p'], float).reshape(-1, 4, 3); U = np.array(m['u'], float).reshape(-1, 4, 2); N = np.array(m['n'], float).reshape(-1, 3)
        I = np.array(m['i'], int) if m.get('i') else np.zeros(len(P), int); G = np.full(len(P), -1)
        keep = (I == 0) | (abs(I) >= 1000)                # (the area's file has its people too: the game itself says where they are now)
        N = np.column_stack([N, m.get('layer') or np.zeros(len(P))])
        at = np.cumsum(keep) - 1; P, U, N, I, G = P[keep], U[keep], N[keep], I[keep], G[keep]
        if not len(P): continue
        for q, i in enumerate(I):
            o = by.get(abs(int(i)))
            if not o: continue
            x0, x1 = P[q, :, 0].min(), P[q, :, 0].max(); row = P[q, :, 2] - P[q, :, 1]; y0, y1 = row.min(), row.max()
            def far(k):
                _, _, _, _, bx, by_, w, h = entries[k]
                return max(0, bx-x0) + max(0, x1-bx-w) + max(0, by_-y0) + max(0, y1-by_-h)
            k = min(o, key=far)
            if far(k) < 40: G[q] = k; matched += 1
            else: unmatched += 1
        piv = {int(at[int(k)]): v for k, v in (m.get('c') or {}).items() if keep[int(k)]}
        sink = np.array([bool(m.get('sink')) or m['tex'] == 'comp' or (m['tex'] == 'atlas' and (I[q] < 0 and N[q, 1] < 1 or not I[q] and P[q, :, 1].max() > 2)) for q in range(len(P))])
        # (a placed thing never sinks, however high it stands: only walls, and what hangs on them: numbers below 0)
        if sink.any():
            P, U, N, I, G, sink, to = cut(P, U, N, I, G, sink); piv = {to[q]: c for q, c in piv.items()}
        h, w = tex[m['tex']].shape
        X = np.zeros((len(P), 4, 12), '<f4'); X[:, :, 0:3] = P; X[:, :, 3] = U[:, :, 0]/w; X[:, :, 4] = U[:, :, 1]/h; X[:, :, 5:8] = N[:, None, :3]; X[:, :, 8] = N[:, None, 3]
        for q, c in piv.items(): X[q, :, 8] = c[0]; X[q, :, 9] = c[1]; X[q, :, 10] = 1
        X[:, :, 11] = sink[:, None]
        for kind, w in enumerate(hiding(m, atlas, pal, P, U, I, G)):
            if w.any(): meshes.append((names.index(m['tex']), bool(m.get('alpha')), (bool(m.get('cast')), bool(m.get('cast')) | 2, 2)[kind], X[w][:, [0, 1, 2, 0, 2, 3]].reshape(-1, 12), G[w].astype('<i4'), P[w], U[w], I[w], m))

    # ---- which of the colours that turn are fire or lava
    def glows(c):
        if not c[1]: return False
        r, g, b = pal[c[0]:c[0]+c[1]].sum(0); return r/c[1] > 75 and b < r*.35 or c[0] == 6 and r > g*1.5
    runs = [c for c in d['cyc'] if glows(c)]
    hot = np.zeros(256, np.uint8); fire = np.zeros(256, bool)
    for c in runs:
        hot[c[0]:c[0]+c[1]] = 1; r, g, b = pal[c[0]:c[0]+c[1]].sum(0)
        if r > 2*b: fire[c[0]:c[0]+c[1]] = True
    # lava painted in colours that stand still
    many = np.bincount(tex['ground'].ravel(), minlength=256); still = (pal[:, 0] > 190) & (pal[:, 1] < pal[:, 0]*.5) & (pal[:, 1] > pal[:, 0]*.25) & (pal[:, 2] < 12) & (hot == 0)
    still &= (many > 1000) & bool(sequel); hot[still] = 1        # (the first game's lava turns; its red sand is no lava)
    coals = np.zeros(256, bool); coals[[32, 77, 148, 170, 222]] = True

    # ---- every light sits in the middle of the glowing dots of the picture that casts it
    F = []
    for t, alpha, cast, X, G, P, U, I, m in meshes:
        if m['tex'] != 'atlas' or not alpha: continue
        for q in range(len(P)):
            i = abs(int(I[q])); p, u = P[q], U[q]
            if i == 10452 and not sequel or abs(p[0][1] - p[3][1]) < 3: continue
            brazier = i == 1299 and not sequel; ok = coals if brazier else fire
            x0, x1 = sorted((int(u[0][0]), int(u[1][0]))); y0, y1 = sorted((int(u[0][1]), int(u[2][1])))
            if x1 <= x0 or y1 <= y0: continue
            ys, xs = np.nonzero(ok[atlas[y0:y1, x0:x1]]); n = len(xs)
            if n < (1 if brazier else 3): continue
            s = (x0 + xs.mean() + .5 - u[0][0])/(u[1][0]-u[0][0]); v = (y0 + ys.mean() + .5 - u[3][1])/(u[0][1]-u[3][1])
            g = dict(n=34 if brazier else n, x0=min(p[0][0], p[1][0]), x1=max(p[0][0], p[1][0]), cz=p[0][2], x=p[0][0]+(p[1][0]-p[0][0])*s, y=p[3][1]+(p[0][1]-p[3][1])*v, z=p[3][2]+(p[0][2]-p[3][2])*v, out=3 if I[q] < 0 else 1, e=int(G[q]))
            o = next((f for f in F if abs(f['x']-g['x']) < 30 and abs(f['z']-g['z']) < 8 and abs(f['y']-g['y']) < 20), None)
            if not o: F.append(g); continue
            for k in 'xyz': o[k] = (o[k]*o['n'] + g[k]*g['n'])/(o['n'] + g['n'])
            o['n'] += g['n']; o['x0'] = min(o['x0'], g['x0']); o['x1'] = max(o['x1'], g['x1'])

    # ---- the light that glowing ground throws round itself
    col = np.zeros((256, 3))
    for c in runs: col[c[0]:c[0]+c[1]] = ((pal[c[0]:c[0]+c[1]]/255)**2.2).mean(0)
    col[still] = (pal[still]/255)**2.2
    e = np.zeros((196, 256, 3)); g = tex['ground'][::2, ::2]; ys, xs = np.nonzero(hot[g])
    np.add.at(e, (ys*2 >> 3, xs*2 >> 3), col[g[ys, xs]]/16)
    for t, alpha, cast, X, G, P, U, I, m in meshes:
        if m['tex'] != 'atlas': continue
        for p, u in zip(P, U):
            if abs(p[0][1]-p[3][1]) > 3: continue
            x0, x1 = sorted((int(u[0][0]), int(u[1][0]))); y0, y1 = sorted((int(u[0][1]), int(u[2][1]))); a = atlas[y0:y1:2, x0:x1:2]; ys, xs = np.nonzero(hot[a])
            if not len(xs): continue
            x = p[0][0]+(p[1][0]-p[0][0])*(x0+xs*2-u[0][0])/(u[1][0]-u[0][0]); z = p[3][2]+(p[0][2]-p[3][2])*(y0+ys*2-u[3][1])/(u[0][1]-u[3][1])
            np.add.at(e, (np.clip(z.astype(int) >> 3, 0, 195), np.clip(x.astype(int) >> 3, 0, 255)), col[a[ys, xs]]/16)
    glow = box(box(e, 1), 2)*.5 + box(box(e, 5), 5)*.9 + box(box(e, 12), 12)*.7
    glow = np.concatenate([glow, np.zeros((196, 256, 1))], 2).astype('<f4')

    with open(out, 'wb') as f:
        I4 = lambda *v: f.write(struct.pack('<%di' % len(v), *v))
        f.write(b'HD2A'); I4(1, region, sequel, len(names), len(meshes), len(entries), len(F))
        for k in names: h, w = tex[k].shape; I4(w, h, 0, 0, {'ground': 0, 'atlas': 2}.get(k, 1)); f.write(tex[k].tobytes())        # (0, 0: no relief)
        for t, alpha, cast, X, G, *_ in meshes: I4(t, alpha, cast, len(G)); f.write(X.tobytes()); f.write(G.tobytes())
        for x in entries: I4(*x)
        for x in F: f.write(struct.pack('<8fi', x['x'], x['y'], x['z'], x['x0'], x['x1'], x['cz'], x['out'], min(2.2, max(.45, math.sqrt(x['n']/24))), x['e']))
        f.write(glow.tobytes()); f.write(hot.tobytes())
    return dict(quads=sum(len(m[4]) for m in meshes), objects=len(entries), named=matched, unnamed=unmatched, flames=len(F))
