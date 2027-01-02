"""pictures.py against scipy.ndimage, where scipy is installed: the same numbers for every way the cutter calls it."""
import numpy as np, scipy.ndimage as nd, pictures as pi
R = np.random.default_rng(7); bad = 0; done = 0
def same(what, x, y):
    global bad, done
    done += 1; x, y = np.asarray(x), np.asarray(y)
    if x.shape != y.shape or not np.array_equal(x, y, equal_nan=x.dtype.kind == 'f'): bad += 1; print('DIFFERS', what, x.dtype, y.dtype, (x != y).sum() if x.shape == y.shape else (x.shape, y.shape))
disc = np.add.outer(np.arange(-8, 9)**2, np.arange(-8, 9)**2) <= 66
half = np.r_[np.ones(30, bool), np.zeros(30, bool)][:, None][::-1]
for shape in ((98, 128), (210, 173)):
    for p in (.03, .4, .6, .93):
        a = nd.uniform_filter(R.random(shape), 3) > np.quantile(nd.uniform_filter(R.random(shape), 3), 1 - p) if p in (.4, .6) else R.random(shape) < p
        m = a | (R.random(shape) < .4)
        for st in (None, np.ones((3, 3)), np.ones((1, 12), bool), np.ones((24, 1), bool), np.ones((4, 4), bool), np.ones((9, 9), bool), np.ones((2, 2), bool), np.ones((1, 33)), disc, half):
            for f in ('dilation', 'erosion', 'opening', 'closing'):
                for it in ((1, 2, 5) if st is None or np.shape(st) == (3, 3) else (1,)): same((f, None if st is None else st.shape, it, p), getattr(nd, 'binary_'+f)(a, st, it), getattr(pi, 'binary_'+f)(a, st, iterations=it))
        for st in (None, np.ones((3, 3))):
            l, n = nd.label(a, st); k, j = pi.label(a, st); same('label', l, k); assert n == j; same('propagation', nd.binary_propagation(m & ~a, st, mask=a), pi.binary_propagation(m & ~a, st, mask=a))
            v = R.random(shape); i = range(n + 1); same('sum', nd.sum(m, l, i), pi.sum(m, l, i)); same('mean', nd.mean(v, l, i), pi.mean(v, l, i)); same('maximum', nd.maximum(m, l, i), pi.maximum(m, l, i)); assert nd.find_objects(l) == pi.find_objects(l)
        same('1d', nd.label(a[5])[0], pi.label(a[5])[0]); same('1d closing', nd.binary_closing(a[5], iterations=3), pi.binary_closing(a[5], iterations=3))
    f = R.random(shape).astype(np.float32)*255; g = R.integers(0, 255, shape); u = g.astype(np.uint8); c = R.integers(0, 255, shape + (3,))
    for x in (f, f*f, g, (g > 99).astype(np.float32)):
        for n in (5, 7, 9, 11, 25): same(('uniform', n, x.dtype), nd.uniform_filter(x, n), pi.uniform_filter(x, n))
    same('uniform constant', nd.uniform_filter(f, 9, mode='constant'), pi.uniform_filter(f, 9, mode='constant')); same('uniform colours', nd.uniform_filter(c, (15, 15, 1)), pi.uniform_filter(c, (15, 15, 1)))
    same('gauss', nd.gaussian_filter(f, (2.5, 3)), pi.gaussian_filter(f, (2.5, 3)))
    for n in (5, 33, (26, 18)):
        for mode in ('reflect', 'constant', 'nearest'): same(('max', n, mode), nd.maximum_filter(u, n, mode=mode), pi.maximum_filter(u, n, mode=mode)); same(('min', n, mode), nd.minimum_filter(u, n, mode=mode), pi.minimum_filter(u, n, mode=mode))
    same('grey', nd.grey_dilation(g, size=(3, 3)), pi.grey_dilation(g, size=(3, 3))); same('median', nd.median_filter(g[3], 41), pi.median_filter(g[3], 41))
print(f'{done - bad} of {done} the same')
raise SystemExit(bad > 0)
