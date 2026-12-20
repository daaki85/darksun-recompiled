#!/usr/bin/env python3
"""The pointer test cases (the pointer test plan's areas), run side by side on displays of their own, then
checked: one CSV row per shot (tests/pointer_check.py) in OUT/rows.csv.

    python3 tests/pointer_suite.py --out /tmp/pt/suite                 # every case
    python3 tests/pointer_suite.py --out /tmp/pt/suite sl-board ds2-map  # those whose names start so
    python3 tests/pointer_suite.py --list

A case is a game, a start (a save, the creation board, the title menu), a window size and its steps. The grid
steps move the system pointer over the window; a sweep moves it fast and stops; a "before"/"after" pair of
shots around a region is the leftover check (tests/pointer_check.py --leftover).
"""
import argparse
import concurrent.futures
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def grid(w, h, nx, ny, t=0.0, gap=0.5, box=None):
    x0, y0, x1, y1 = box or (0, 0, w - 1, h - 1)
    out = []
    for j in range(ny):
        for i in range(nx):
            out.append(f'{t:.2f}:winmove={x0 + i * (x1 - x0) // max(1, nx - 1)},{y0 + j * (y1 - y0) // max(1, ny - 1)}')
            t += gap
    return out, t


def edges(w, h, t=0.0, gap=0.5):
    """The corners, the edges' middles and the centre, and a pixel in from each."""
    pts = [(0, 0), (w // 2, 0), (w - 1, 0), (0, h // 2), (w // 2, h // 2), (w - 1, h // 2), (0, h - 1), (w // 2, h - 1),
           (w - 1, h - 1), (1, 1), (w - 2, h - 2), (1, h // 2), (w - 2, h // 2), (w // 2, 1), (w // 2, h - 2)]
    out = []
    for x, y in pts:
        out.append(f'{t:.2f}:winmove={x},{y}')
        t += gap
    return out, t


def sweeps(w, h, t=0.0, lines=None):
    """Fast sweeps across the window, each stopping on a point and shot there at once and a second later."""
    out = []
    for x0, y0, x1, y1 in lines or [(0, h // 2, w - 1, h // 2), (w // 2, 0, w // 2, h - 1), (0, 0, w - 1, h - 1),
                                    (w - 1, 0, 0, h - 1)]:
        out.append(f'{t:.2f}:winsweep={x0},{y0},{x1},{y1}')
        out.append(f'{t + 1.0:.2f}:winshot=after-sweep')
        t += 1.6
    return out, t


def motion(w, h, t=0.0, lines=None):
    """Sweeps that stop, each shot just after the stop and as it settles (run with --settle 0.02): the arrow
    must be one, at the hand, within two pictures, and leave nothing behind."""
    out = []
    lines = lines or []
    fr = [(0.08, 0.92), (0.5, 0.5), (0.92, 0.08), (0.3, 0.6), (0.75, 0.2), (0.1, 0.5), (0.9, 0.5), (0.5, 0.1), (0.5, 0.9)]
    for k in range(len(fr) - 1):
        lines.append((int(fr[k][0] * w), int(fr[k][1] * h), int(fr[k + 1][0] * w), int(fr[k + 1][1] * h)))
    rest = [(w * 15 // 100, h * 15 // 100), (w * 85 // 100, h * 15 // 100), (w * 15 // 100, h * 85 // 100),
            (w * 85 // 100, h * 85 // 100)]
    for x0, y0, x1, y1 in lines:
        # the hand first rests far from the line (the "before" picture, the region clean), then goes to its start,
        # sweeps to its end and stops
        cx, cy = max(rest, key=lambda p: min(abs(p[0] - x0) + abs(p[1] - y0), abs(p[0] - x1) + abs(p[1] - y1)))
        out.append(f'{t:.2f}:winmove={cx},{cy}')
        out.append(f'{t + 0.6:.2f}:winshot=before')
        out.append(f'{t + 0.8:.2f}:winmove={x0},{y0}')
        out.append(f'{t + 1.3:.2f}:winsweep={x0},{y0},{x1},{y1}')
        for dt in (0.05, 0.12, 0.25, 0.6, 1.2):
            out.append(f'{t + 1.3 + dt:.2f}:winshot=after-{dt}')
        # back to the resting point: the picture must be the "before" one again (the leftover check)
        out.append(f'{t + 2.6:.2f}:winmove={cx},{cy}')
        out.append(f'{t + 3.4:.2f}:winshot=return')
        t += 3.8
    return out, t


def zooms(w, h, t, nx, ny, start_zoom=8):
    """A grid at each zoom from 2x in (the wheel turned with the pointer over the map's middle)."""
    out = []
    for step in range(5):
        if step:
            out += [f'{t:.2f}:winmove={w // 2},{h // 3}', f'{t + 0.3:.2f}:winwheel=1']
            t += 2.5
        g, t = grid(w, h, nx, ny, t)
        out += g
        t += 0.5
    return out, t


def case_list():
    cases = []
    for game, tag, save, inv_key in (('ds1o', 'sl', 'pens-after-arena', 'I'), ('ds2o', 'ds2', 'ravager-after-ambush', 'I')):
        for w, h in ((1280, 720), (1920, 1080), (1000, 700)):
            size = f'{w}x{h}'
            # 1. the creation board: a grid, the edges, sweeps; then the pick windows (SPELLS's place, PSIONICS's)
            g, t = grid(w, h, 24, 14)
            e, t = edges(w, h, t + 0.5)
            s, t = sweeps(w, h, t + 0.5)
            cases.append({'name': f'{tag}-board-{size}', 'game': game, 'start': ['--board'], 'window': size,
                          'steps': g + e + s})
            # 2. the wide inventory sheet
            g, t = grid(w, h, 24, 14, 2.0)
            e, t = edges(w, h, t + 0.5)
            s, t = sweeps(w, h, t + 0.5)
            cases.append({'name': f'{tag}-inventory-{size}', 'game': game, 'start': ['--save', save], 'window': size,
                          'steps': [f'0:winmove={w // 2},{h // 2}', f'0.5:key={inv_key}'] + g + e + s})
            # 3. the map at each zoom, 2x to 5x
            z, t = zooms(w, h, 1.0, 16, 9)
            cases.append({'name': f'{tag}-map-zoom-{size}', 'game': game, 'start': ['--save', save, '--zoom', '8'],
                          'window': size, 'steps': [f'0:winmove={w // 2},{h // 3}'] + z})
            # 4. the outer map, the rim: its edges and a band round the game's view, at 3x
            e, t = edges(w, h, 1.0)
            s, t = sweeps(w, h, t + 0.5)
            g, t = grid(w, h, 20, 12, t + 0.5)
            cases.append({'name': f'{tag}-rim-{size}', 'game': game, 'start': ['--save', save, '--zoom', '12'],
                          'window': size, 'steps': [f'0:winmove={w // 2},{h // 3}'] + e + s + g})
        # motion: quick sweeps that stop, shot at once, on the board, the inventory and the map at 2x (busiest)
        w, h = 1280, 720
        m, t = motion(w, h)
        cases.append({'name': f'{tag}-motion-board', 'game': game, 'start': ['--board'], 'window': f'{w}x{h}',
                      'steps': m, 'extra': ['--settle', '0.0']})
        m, t = motion(w, h, 2.0)
        cases.append({'name': f'{tag}-motion-inventory', 'game': game, 'start': ['--save', save], 'window': f'{w}x{h}',
                      'steps': [f'0:winmove={w // 2},{h // 2}', f'0.5:key={inv_key}'] + m, 'extra': ['--settle', '0.0']})
        m, t = motion(w, h, 1.0)
        cases.append({'name': f'{tag}-motion-map2x', 'game': game, 'start': ['--save', save, '--zoom', '8'],
                      'window': f'{w}x{h}', 'steps': m, 'extra': ['--settle', '0.0']})
        # the board's pick windows: SPELLS pressed (below the board, right), a grid over the window it opens, and
        # quick sweeps; then the same for PSIONICS
        g1, t = grid(w, h, 16, 9, 3.0)
        m1, t = motion(w, h, t + 0.5)
        cases.append({'name': f'{tag}-board-picks', 'game': game, 'start': ['--board'], 'window': f'{w}x{h}',
                      'steps': [f'0:winclick={w * 61 // 100},{h * 913 // 1000}'] + g1 + m1, 'extra': ['--settle', '0.35']})
        # the window resized and put to full screen and back with the hand still (the arrow must follow the hand
        # to its new spot of the picture at once), on the map and on the board
        rs = [f'0:winmove={w * 2 // 3},{h // 3}', '1:winshot=still', '2:winresize=1000,700', '3.5:winshot=resized-4-3',
              '4:winresize=1600,900', '5.5:winshot=resized-16-9', '6:winfull=1', '8:winshot=full', '9:winfull=0',
              '11:winshot=back', '12:winresize=1280,720', '13.5:winshot=as-before']
        cases.append({'name': f'{tag}-resize-map', 'game': game, 'start': ['--save', save, '--zoom', '12'],
                      'window': f'{w}x{h}', 'steps': rs, 'extra': ['--settle', '0.4']})
        cases.append({'name': f'{tag}-resize-board', 'game': game, 'start': ['--board'], 'window': f'{w}x{h}',
                      'steps': rs, 'extra': ['--settle', '0.4']})
        # the first click with no move after a screen change (cause D): the inventory opened by key with the
        # mouse resting over the sheet's right side, a shot, then a click there with no move; and the map again
        cases.append({'name': f'{tag}-rest-click', 'game': game, 'start': ['--save', save, '--zoom', '12'],
                      'window': f'{w}x{h}', 'extra': ['--settle', '0.4'],
                      'steps': [f'0:winmove={w * 3 // 4},{h // 3}', '1:winshot=map-rest', f'2:key={inv_key}',
                                '4:winshot=sheet-rest', '5:winshot=sheet-rest-2', f'6:winclick={w * 3 // 4},{h // 3}',
                                '8:key=ESC', '10:winshot=map-back', f'11:winmove={w // 5},{h // 2}', '12:key=TAB',
                                '14:winshot=menu-rest', '15:key=ESC', '17:winshot=map-again']})
    return cases


def run_case(c, out, display):
    folder = os.path.join(out, c['name'])
    steps_file = folder + '.steps'
    os.makedirs(out, exist_ok=True)
    with open(steps_file, 'w') as f:
        f.write(' '.join(c['steps']))
    cmd = [sys.executable, os.path.join(HERE, 'pointer_run.py'), '--game', c['game'], '--window', c['window'],
           '--display', display, '--steps-file', steps_file, '--out', folder] + c['start'] + c.get('extra', [])
    r = subprocess.run(cmd, capture_output=True, text=True)
    chk = subprocess.run([sys.executable, os.path.join(HERE, 'pointer_check.py'), folder, '--case', c['name'],
                          '--game', c['game'], '--csv', os.path.join(folder, 'rows.csv')], capture_output=True, text=True)
    return c['name'], (r.stdout + r.stderr).strip().splitlines()[-1:] + chk.stdout.splitlines()[:1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('names', nargs='*')
    ap.add_argument('--out', default='/tmp/pt/suite')
    ap.add_argument('-j', '--jobs', type=int, default=2)
    ap.add_argument('--list', action='store_true')
    a = ap.parse_args()
    cases = [c for c in case_list() if not a.names or any(c['name'].startswith(n) for n in a.names)]
    if a.list:
        for c in cases:
            print(c['name'], len(c['steps']), 'steps')
        return 0
    displays = [f':{60 + k}' for k in range(a.jobs)]
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        free = list(displays)
        futures = {}
        pending = list(cases)
        while pending or futures:
            while pending and free:
                c = pending.pop(0)
                d = free.pop(0)
                futures[ex.submit(run_case, c, a.out, d)] = d
            done, _ = concurrent.futures.wait(futures, return_when=concurrent.futures.FIRST_COMPLETED)
            for f in done:
                free.append(futures.pop(f))
                name, lines = f.result()
                print(name, '|', ' | '.join(lines), flush=True)
    # every case's rows in one file
    with open(os.path.join(a.out, 'rows.csv'), 'w') as allf:
        first = True
        for c in case_list():
            p = os.path.join(a.out, c['name'], 'rows.csv')
            if os.path.exists(p):
                lines = open(p).read().splitlines()
                allf.write('\n'.join(lines if first else lines[1:]) + '\n')
                first = False
    return 0


if __name__ == '__main__':
    sys.exit(main())
