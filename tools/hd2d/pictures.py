"""The picture operations the cutter needs (growing and shrinking shapes, telling patches apart, blurs), with numpy alone.

They give what scipy.ndimage's functions of the same names give, number for number, for the ways the cutter calls them (tests: test_pictures.py):
scipy would be another 37 MB for every player."""
import numpy as np
from numpy.lib.stride_tricks import sliding_window_view

MODES = {'reflect': 'symmetric', 'nearest': 'edge', 'constant': 'constant'}


# ---------------------------------------------------------------- shapes: grow, shrink, open, close

def _cross(n): return [d for a in range(n) for d in (tuple(-(b == a) for b in range(n)), tuple(int(b == a) for b in range(n)))]


def _moved(out, a, d, join):
    """OUT joined with A moved by D; what comes from outside is False."""
    to = tuple(slice(max(0, -s), a.shape[k] - max(0, s)) for k, s in enumerate(d)); of = tuple(slice(max(0, s), a.shape[k] + min(0, s)) for k, s in enumerate(d))
    if any(abs(s) >= a.shape[k] for k, s in enumerate(d)):
        if join is np.logical_and: out[...] = False
        return
    if join is np.logical_and:
        for k, s in enumerate(d):                       # (the edge that looks outside)
            if s: out[tuple([slice(None)]*k + [slice(0, -s) if s < 0 else slice(a.shape[k] - s, None)])] = False
    join(out[to], a[of], out=out[to])


def _window(a, k, before, size, full):
    """Along axis K: is any (FULL: all) of A True in the SIZE places from BEFORE places back? Outside is False."""
    n = a.shape[k]; c = np.zeros(a.shape[:k] + (n + 1,) + a.shape[k+1:], np.int32); np.cumsum(a, k, out=c[tuple([slice(None)]*k + [slice(1, None)])])
    lo = np.clip(np.arange(n) - before, 0, n); hi = np.clip(np.arange(n) - before + size, 0, n); got = c.take(hi, k) - c.take(lo, k)
    return got == size if full else got > 0


def _step(a, structure, full):
    """One growing (FULL: shrinking) by STRUCTURE."""
    if structure is None:
        out = a.copy()
        for d in _cross(a.ndim): _moved(out, a, d, np.logical_and if full else np.logical_or)
        return out
    s = np.asarray(structure, bool); mid = [n//2 for n in s.shape]
    if s.all():
        for k, n in enumerate(s.shape):
            if n > 1: a = _window(a, k, mid[k] if full else n - 1 - mid[k], n, full)
        return a
    out = np.ones_like(a) if full else np.zeros_like(a)
    for at in np.argwhere(s): _moved(out, a, tuple(int(v) - m if full else m - int(v) for v, m in zip(at, mid)), np.logical_and if full else np.logical_or)
    return out


def _times(a, structure, iterations, full):
    a = np.asarray(a) != 0
    if structure is not None and iterations > 1 and np.all(structure) and all(n % 2 for n in np.shape(structure)):      # (a block, again and again: one bigger block)
        structure = np.ones([(n - 1)*iterations + 1 for n in np.shape(structure)], bool); iterations = 1
    for _ in range(iterations): a = _step(a, structure, full)
    return a


def binary_dilation(a, structure=None, iterations=1): return _times(a, structure, iterations, False)
def binary_erosion(a, structure=None, iterations=1): return _times(a, structure, iterations, True)
def binary_opening(a, structure=None, iterations=1): return binary_dilation(binary_erosion(a, structure, iterations), structure, iterations)
def binary_closing(a, structure=None, iterations=1): return binary_erosion(binary_dilation(a, structure, iterations), structure, iterations)


def binary_propagation(a, structure=None, mask=None):
    """A, and every patch of MASK that it is in or touches."""
    a = np.asarray(a) != 0; l, n = label(mask, structure); hit = np.zeros(n + 1, bool); hit[l[binary_dilation(a, structure)]] = True; hit[0] = False
    return a | hit[l]


# ---------------------------------------------------------------- patches

def label(a, structure=None):
    """The patches of A, numbered from 1 in the order a reader meets them. They hang together by their sides, or with a 3 by 3 STRUCTURE by their corners too."""
    a = np.asarray(a) != 0
    if a.ndim == 1: l, n = label(a[None]); return l[0], n
    corner = int(structure is not None and np.all(structure)); h, w = a.shape
    e = np.diff(np.pad(a, ((0, 0), (1, 1))).astype(np.int8), axis=1)
    row, first = np.nonzero(e == 1); last = np.nonzero(e == -1)[1]; n = len(row)        # the unbroken stretches of each row: LAST is the place after
    if not n: return np.zeros(a.shape, np.int32), 0
    wide = w + 2; lo = np.searchsorted(row*wide + last, (row - 1)*wide + first - corner, 'right'); hi = np.searchsorted(row*wide + first, (row - 1)*wide + last + corner, 'left')
    many = np.maximum(hi - lo, 0); many[row == 0] = 0
    under = np.repeat(np.arange(n), many); over = np.arange(len(under)) - np.repeat(np.cumsum(many) - many, many) + np.repeat(lo, many)     # which stretches touch one of the row above
    root = np.arange(n)
    while len(under):
        x, y = root[under], root[over]; keep = x != y
        if not keep.any(): break
        under, over, x, y = under[keep], over[keep], x[keep], y[keep]; np.minimum.at(root, np.maximum(x, y), np.minimum(x, y))
        while True:
            up = root[root]
            if (up == root).all(): break
            root = up
    number = np.cumsum(root == np.arange(n))[root]; step = np.zeros(h*w + 1, np.int64)
    step[row*w + first] = number; np.subtract.at(step, row*w + last, number)
    return np.cumsum(step[:-1]).reshape(a.shape).astype(np.int32), int(number.max())


def sum(a, l, index): return np.bincount(l.ravel(), weights=np.broadcast_to(a, l.shape).ravel().astype(float), minlength=len(index))[np.asarray(index)]
def mean(a, l, index):
    with np.errstate(invalid='ignore', divide='ignore'): return sum(a, l, index)/np.bincount(l.ravel(), minlength=len(index))[np.asarray(index)]


def maximum(a, l, index):
    """The largest of A (True and False) in each patch."""
    return (sum(a, l, index) > 0).astype(float)


def find_objects(l):
    """For each patch the rows and columns it lies in."""
    out = []; y, x = np.nonzero(l); v = l[y, x]; n = int(l.max()) if l.size else 0
    box = [np.full(n + 1, l.size), np.full(n + 1, -1), np.full(n + 1, l.size), np.full(n + 1, -1)]
    np.minimum.at(box[0], v, y); np.maximum.at(box[1], v, y); np.minimum.at(box[2], v, x); np.maximum.at(box[3], v, x)
    for i in range(1, n + 1): out.append((slice(int(box[0][i]), int(box[1][i]) + 1), slice(int(box[2][i]), int(box[3][i]) + 1)) if box[1][i] >= 0 else None)
    return out


# ---------------------------------------------------------------- filters

def _sizes(a, size): return (size,)*a.ndim if np.isscalar(size) else tuple(size)


def _padded(a, k, before, after, mode):
    return np.pad(a, [(before, after) if j == k else (0, 0) for j in range(a.ndim)], mode=MODES[mode])


def uniform_filter(a, size, mode='reflect'):
    a = np.asarray(a)
    for k, n in enumerate(_sizes(a, size)):
        if n <= 1: continue
        x = np.moveaxis(_padded(a, k, n//2, n - n//2 - 1, mode), k, -1).astype(float); c = np.empty(x.shape[:-1] + (x.shape[-1] - n + 1,))
        c[..., 0] = np.cumsum(x[..., :n], -1)[..., -1]; c[..., 1:] = x[..., n:] - x[..., :-n]; np.cumsum(c, -1, out=c)     # (added up in scipy's order, so the last digit is the same)
        a = np.moveaxis((c/n).astype(a.dtype), -1, k)
    return a


def _extreme(a, size, mode, pick):
    a = np.asarray(a)
    for k, n in enumerate(_sizes(a, size)):
        if n <= 1: continue
        x = np.moveaxis(_padded(a, k, n//2, n - n//2 - 1, mode), k, -1); have = 1
        while have*2 <= n: x = pick(x[..., :-have], x[..., have:]); have *= 2                   # (of HAVE places from each on)
        if have < n: x = pick(x[..., :x.shape[-1] - (n - have)], x[..., n - have:])
        a = np.moveaxis(x, -1, k)
    return a


def maximum_filter(a, size, mode='reflect'): return _extreme(a, size, mode, np.maximum)
def minimum_filter(a, size, mode='reflect'): return _extreme(a, size, mode, np.minimum)
def grey_dilation(a, size): return maximum_filter(a, size)
def median_filter(a, size): return np.sort(sliding_window_view(np.pad(a, (size//2, size - size//2 - 1), mode='symmetric'), size), -1)[..., size//2]


def gaussian_filter(a, sigma):
    a = np.asarray(a)
    for k, s in enumerate(sigma):
        r = int(4*float(s) + .5); w = np.exp(-.5/(s*s)*np.arange(-r, r + 1)**2); w = w/w.sum(); x = np.moveaxis(_padded(a, k, r, r, 'reflect'), k, -1).astype(float)
        n = x.shape[-1] - 2*r; out = x[..., r:r+n]*w[r]
        for j in range(-r, 0): out += (x[..., r+j:r+j+n] + x[..., r-j:r-j+n])*w[r+j]
        a = np.moveaxis(out.astype(a.dtype), -1, k)
    return a
