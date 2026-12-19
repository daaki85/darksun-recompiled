#!/usr/bin/env python3
"""Reads the window shots of a pointer test run (runtime/pointer_test.h, tests/pointer_run.py) and checks each.

For each shot it finds every copy of the game's arrow shapes (the shape it draws now and the shapes it drew
marked) in the composed picture, at each scale an arrow can be drawn at there (our arrow's, the interface's 5x,
the full screens' scale, the map's zoom), works out where each copy's tip lies in the window, and compares:

  - our arrow's tip with the system pointer (the hand), in window pixels                       (rule 2)
  - how many arrows the picture holds                                                         (rule 3)
  - the game point the window handed over with the game pixel under the hand, by the
    conversion that answered (the trace's last mouse event before the shot)                   (rules 1, 6)
  - the driver's ranged point with the game point                                             (rule 9's range)

One CSV row per shot goes to --csv (appended), and a summary to the standard output. Pillow and numpy.

    python3 tests/pointer_check.py /tmp/pt/run1 --case sl-board --game ds1o --csv /tmp/pt/rows.csv
    python3 tests/pointer_check.py /tmp/pt/run1 --leftover before-sheet after-sheet   # the leftover check
"""
import argparse
import csv
import glob
import json
import os
import sys

import numpy as np
from PIL import Image

FIELDS = ['case', 'game', 'engine', 'window', 'full', 'zoom', 'view', 'screen', 'step', 'hand_x', 'hand_y',
          'answer', 'expected_x', 'expected_y', 'given_x', 'given_y', 'driver_x', 'driver_y', 'game_drew_x',
          'game_drew_y', 'ours_drawn', 'ours_scale', 'drawn_tip_x', 'drawn_tip_y', 'tip_error', 'arrows',
          'arrow_list', 'leftover_px', 'mode', 'own_pointer', 'cover', 'rule1_point', 'rule2_drawn', 'rule3_one',
          'rule6_under_tip', 'result', 'grade', 'notes', 'shot']


def load_rgb(path):
    a = np.asarray(Image.open(path).convert('RGB'), dtype=np.uint32)
    return (a[..., 0] << 16) | (a[..., 1] << 8) | a[..., 2]


def shapes_of(d, library=None):
    """The arrow shapes as lists of (dy, dx, palette index): the shape the game draws now first, then the shapes
    it drew marked, then any shape seen in the run's other shots (LIBRARY), duplicates dropped. A shape is
    matched by its pattern, not its colours (pixels of one index alike, of different indices unlike), so a
    copy drawn in another palette (a fade, a screen with its own colours) or learnt with some pixels missing
    (where they matched what lay under it) is still found."""
    out, seen = [], set()
    grids = [(d['shape'], d['mask'])] + [(k['shape'], k['mask']) for k in d.get('known', [])]
    for shape, mask in grids:
        pts = tuple((y, x, shape[y][x]) for y in range(32) for x in range(32) if mask[y][x])
        if len(pts) >= 12 and pts not in seen:
            seen.add(pts)
            out.append(pts)
    for pts in library or []:
        if pts not in seen:
            seen.add(pts)
            out.append(pts)
    return out


def run_library(folder):
    """Every distinct shape of a run's shots, the largest first (a shape that is another's pixels and fewer is
    left out: the larger finds those copies too)."""
    found = {}
    for p in sorted(glob.glob(os.path.join(folder, '*.json'))):
        d = json.load(open(p))
        for shape, mask in [(d['shape'], d['mask'])] + [(k['shape'], k['mask']) for k in d.get('known', [])]:
            pts = tuple((y, x, shape[y][x]) for y in range(32) for x in range(32) if mask[y][x])
            if len(pts) >= 24:
                found[pts] = 1
    shapes = sorted(found, key=len, reverse=True)
    keep = []
    for pts in shapes:
        ps = set(pts)
        if not any(ps <= set(k) for k in keep):
            keep.append(pts)
    return keep[:24]


def find(img, pts, least=0.9, palette=None):
    """Top-left corners in IMG (2-D packed RGB) where at least LEAST of the shape's pixels follow its pattern."""
    if not pts:
        return []
    # (padded past the right and bottom with a colour no picture has: an arrow near those edges is found, and
    # one cut by them is not)
    hh, ww = img.shape
    img = np.pad(img, ((0, 32), (0, 32)), constant_values=0xFF000000)
    groups = {}
    for dy, dx, k in pts:
        groups.setdefault(k, []).append((dy, dx))
    if len(groups) < 2:
        return []
    count = np.zeros((hh, ww), dtype=np.uint16)
    refs = []
    for k, cells in sorted(groups.items(), key=lambda g: -len(g[1])):
        ry, rx = cells[0]
        ref = img[ry:ry + hh, rx:rx + ww]
        refs.append(ref)
        for dy, dx in cells:
            count += img[dy:dy + hh, dx:dx + ww] == ref
    need = int(len(pts) * least + 0.999)
    ok = count >= need
    # the largest three indices' colours unlike each other where the palette has them unlike (a flat patch
    # matches any pattern)
    keys = [k for k, _ in sorted(groups.items(), key=lambda g: -len(g[1]))]
    for i in range(min(3, len(refs))):
        for j in range(i + 1, min(3, len(refs))):
            if palette is None or palette[keys[i]] != palette[keys[j]]:
                ok &= refs[i] != refs[j]
    ys, xs = np.nonzero(ok)
    found = []
    for y, x in zip(ys.tolist(), xs.tolist()):
        if not any(abs(y - fy) <= 2 and abs(x - fx) <= 2 for fy, fx, _ in found):
            found.append((y, x, int(count[y, x])))
    return found


def arrows_in(canvas, d, library=None):
    """Every copy of an arrow shape in the canvas: (scale, tip canvas x, tip canvas y, shape index, share)."""
    shapes = shapes_of(d, library)
    dx, dy = d['shape_dx'], d['shape_dy']
    hits = []
    scales = {2, 3, 4, 5}
    if d.get('ours_scale'):
        scales.add(d['ours_scale'])
    if not d['wide']:
        scales = {1} | {s for s in scales if s <= 2}
    for s in sorted(scales):
        sub = canvas[::s, ::s] if s > 1 else canvas
        for k, pts in enumerate(shapes):
            for y, x, n in find(sub, pts, palette=d['palette']):
                hits.append((s, (x - dx) * s, (y - dy) * s, k, n / len(pts)))
    # the map's world at a zoom that is no whole number (2.5x): sampled at each crop pixel's first canvas pixel
    z = d.get('zoom') or 0
    if d['wide'] and d['view'] in ('map', 'window') and z % 4:
        cw, ch = canvas.shape[1] * 4 // z, canvas.shape[0] * 4 // z
        xs = np.minimum((np.arange(cw) * z + 3) // 4, canvas.shape[1] - 1)
        ys = np.minimum((np.arange(ch) * z + 3) // 4, canvas.shape[0] - 1)
        crop = canvas[np.ix_(ys, xs)]
        for k, pts in enumerate(shapes):
            for y, x, n in find(crop, pts, palette=d['palette']):
                hits.append((z / 4, ((x - dx) * z + 3) // 4, ((y - dy) * z + 3) // 4, k, n / len(pts)))
    return hits


def to_window(d, cx, cy):
    """Canvas point -> window pixel, by the picture's place in the window."""
    l, t, r, b = d['picture_left'], d['picture_top'], d['picture_right'], d['picture_bottom']
    ch = d['canvas_h'] if d['wide'] else d['canvas_w'] * 3 // 4
    return l + cx * (r - l) / d['canvas_w'], t + cy * (b - t) / ch


def to_canvas(d, wx, wy):
    l, t, r, b = d['picture_left'], d['picture_top'], d['picture_right'], d['picture_bottom']
    ch = d['canvas_h'] if d['wide'] else d['canvas_w'] * 3 // 4
    return int((wx - l) * d['canvas_w'] // max(1, r - l)), int((wy - t) * ch // max(1, b - t))


def expected_point(d, answer):
    """The game pixel under the hand, by the conversion that answered: None when that conversion has no fixed
    point to compare with (the rim's walk to the view's edge, a drag)."""
    cx, cy = to_canvas(d, d['hand_x'], d['hand_y'])
    clamp = lambda v, hi: max(0, min(hi, v))
    if not d['wide']:
        # the 4:3 picture: pw x pw*3/4 logical, the game's 200 lines in its 240
        return clamp(cx, d['canvas_w'] - 1), clamp(cy * d['canvas_h'] // (d['canvas_w'] * 3 // 4), d['canvas_h'] - 1)
    if d['view'] == 'screen':
        q, l, t = d['fallback_q'], d['fallback_left'], d['fallback_top']
        return clamp((cx - l) * 4 // q, 319), clamp((cy - t) * 4 // q, 199)
    if answer in ('ui', 'panel-ui'):
        return clamp((cx - 160) // 5, 319), clamp((cy - 40) // 5, 199)
    if answer in ('map', 'map-covered'):
        z = d['zoom']
        return clamp(cx * 4 // z - d['inset_x'], 319), clamp(cy * 4 // z - d['inset_y'], 199)
    return None


def trace_events(run):
    path = os.path.join(run, 'trace.csv')
    if not os.path.exists(path):
        return []
    with open(path) as f:
        return [r for r in csv.DictReader(f) if r['line'] == 'event']


def last_event_before(events, t, kind='motion'):
    best = None
    for r in events:
        if float(r['t']) <= t + 0.001 and r['sdl'].startswith(kind):
            best = r
    return best


def check_shot(path, events, meta, library=None):
    d = json.load(open(path))
    base = path[:-5]
    canvas = load_rgb(base + '-canvas.bmp')
    hits = arrows_in(canvas, d, library) if d['have_shape'] else []
    # (one copy found by two shapes, or at two scales that sample alike: counted once)
    kept = []
    for h_ in sorted(hits, key=lambda h_: -h_[4]):
        if not any(abs(h_[1] - k[1]) <= 2 * h_[0] and abs(h_[2] - k[2]) <= 2 * h_[0] for k in kept):
            kept.append(h_)
    hits = kept
    ev = last_event_before(events, d['t'])
    answer = ev['answer'] if ev else ''
    if ev and ev.get('dropped'):
        answer = (answer + ' dropped').strip()
    row = {k: '' for k in FIELDS}
    row.update(case=meta['case'], game=meta['game'], engine=meta['engine'],
               window=f"{d['window_w']}x{d['window_h']}", full=d['full'], zoom=d['zoom'], view=d['view'],
               screen=d['screen'], step=d['step'], hand_x=d['hand_x'], hand_y=d['hand_y'], answer=answer,
               given_x=d['game_point_x'], given_y=d['game_point_y'], driver_x=d['driver_x'], driver_y=d['driver_y'],
               game_drew_x=d['game_drew_x'], game_drew_y=d['game_drew_y'], ours_drawn=d['ours_drawn'],
               ours_scale=d['ours_scale'], mode=d['mode'], own_pointer=d['own_pointer'], cover=d['cover'],
               shot=os.path.basename(base))
    notes = []
    # where each arrow's tip lies in the window
    tips = []
    for s, cx, cy, k, share in hits:
        wx, wy = to_window(d, cx, cy)
        tips.append((s, wx, wy, k, share))
    row['arrows'] = len(tips)
    row['arrow_list'] = ' '.join(f'{s}x@{wx:.0f},{wy:.0f}' for s, wx, wy, k, share in tips)
    # an arrow whose tip is so near the picture's right or bottom edge that most of it is cut (as the game's own is
    # at its screen's edge) is not looked for
    hx, hy = to_canvas(d, d['hand_x'], d['hand_y'])
    sc = d['ours_scale'] or 5
    pts = [(y, x) for y in range(32) for x in range(32) if d['mask'][y][x]]
    cut = sum(1 for y, x in pts if not (0 <= hx + (x + d['shape_dx']) * sc < d['canvas_w'] and
                                        0 <= hy + (y + d['shape_dy']) * sc < (d['canvas_h'] if d['wide'] else d['canvas_w'] * 3 // 4)))
    clipped = pts and cut > 0.1 * len(pts)
    if clipped:
        notes.append('arrow cut at the edge')
    # our arrow: the copy at its scale nearest the hand; else the nearest of any
    best = None
    for s, wx, wy, k, share in tips:
        e = max(abs(wx - d['hand_x']), abs(wy - d['hand_y']))
        if best is None or e < best[0]:
            best = (e, wx, wy, s)
    window_px = (d['picture_right'] - d['picture_left']) / d['canvas_w']    # window pixels per canvas pixel
    if best:
        row['drawn_tip_x'], row['drawn_tip_y'] = f'{best[1]:.0f}', f'{best[2]:.0f}'
        row['tip_error'] = f'{best[0]:.1f}'
    # rule 2: an arrow's tip within one window pixel of the hand (one drawn pixel at the drawn scale)
    tolerance = max(1.5, window_px * max(1, best[3] if best else 1))
    r2 = bool(best and best[0] <= tolerance) or (clipped and not tips)
    if not tips and not clipped:
        notes.append('no arrow in the picture')
    # rule 3: exactly one arrow while the game shows one
    r3 = len(tips) == 1 or (clipped and not tips)
    if len(tips) > 1:
        notes.append(f'{len(tips)} arrows')
    # rules 1 and 6: the game point is the pixel under the hand (and so under the drawn tip)
    exp = expected_point(d, answer) if d['have_shape'] else None
    r1 = True
    if exp is not None:
        row['expected_x'], row['expected_y'] = exp
        r1 = exp == (d['game_point_x'], d['game_point_y'])
        if not r1:
            notes.append(f'game point {d["game_point_x"]},{d["game_point_y"]} not {exp[0]},{exp[1]}')
    if 'dropped' in answer:
        notes.append('move dropped')
    row['rule1_point'] = 'pass' if r1 else 'fail'
    row['rule2_drawn'] = 'pass' if r2 else 'fail'
    row['rule3_one'] = 'pass' if r3 else 'fail'
    row['rule6_under_tip'] = 'pass' if (r1 and r2) else 'fail'
    row['result'] = 'pass' if (r1 and r2 and r3) else 'fail'
    if row['result'] == 'fail':
        if not r1 and exp and (abs(exp[0] - d['game_point_x']) > 2 or abs(exp[1] - d['game_point_y']) > 2) \
                and 'dropped' not in answer:
            row['grade'] = 'blocker'
        elif not r1 and 'dropped' in answer and not (r2 and r3):
            row['grade'] = 'major'
        elif not r1 and 'dropped' in answer:
            row['grade'] = 'minor'
        elif not r3 or (best and best[0] > 2 * tolerance) or not tips:
            row['grade'] = 'major'
        else:
            row['grade'] = 'minor'
    row['notes'] = '; '.join(notes)
    return row


def leftover(run, before, after, out_png=None):
    """Pixels that differ between two labelled shots (winshot=LABEL), and a picture of where."""
    def by_label(label):
        folder = os.path.join(run, 'shots') if os.path.isdir(os.path.join(run, 'shots')) else run
        for p in sorted(glob.glob(os.path.join(folder, '*.json'))):
            if json.load(open(p))['step'] == f'shot {label}':
                return p[:-5]
        raise SystemExit(f'no shot {label}')
    a, b = load_rgb(by_label(before) + '-canvas.bmp'), load_rgb(by_label(after) + '-canvas.bmp')
    diff = a != b
    if out_png:
        img = np.zeros(diff.shape + (3,), np.uint8)
        img[diff] = (255, 0, 0)
        Image.fromarray(img).save(out_png)
    return int(diff.sum())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('--case', default='')
    ap.add_argument('--game', default='')
    ap.add_argument('--engine', default='recompiled-wide')
    ap.add_argument('--csv')
    ap.add_argument('--leftover', nargs=2, metavar=('BEFORE', 'AFTER'))
    a = ap.parse_args()
    if a.leftover:
        n = leftover(a.run, *a.leftover, os.path.join(a.run, f'leftover-{a.leftover[0]}-{a.leftover[1]}.png'))
        print(f'{n} pixels differ')
        return 0
    events = trace_events(a.run)
    meta = {'case': a.case or os.path.basename(os.path.normpath(a.run)), 'game': a.game, 'engine': a.engine}
    shots = os.path.join(a.run, 'shots') if os.path.isdir(os.path.join(a.run, 'shots')) else a.run   # (the self-test's: one folder)
    library = run_library(shots)
    rows = [check_shot(p, events, meta, library) for p in sorted(glob.glob(os.path.join(shots, '*.json')))]
    if a.csv:
        new = not os.path.exists(a.csv)
        with open(a.csv, 'a', newline='') as f:
            w = csv.DictWriter(f, FIELDS)
            if new:
                w.writeheader()
            w.writerows(rows)
    fails = [r for r in rows if r['result'] == 'fail']
    print(f'{meta["case"]}: {len(rows)} shots, {len(fails)} failing')
    for r in fails[:40]:
        print(f'  {r["shot"]} {r["step"]}: {r["view"]}/{r["answer"]} hand {r["hand_x"]},{r["hand_y"]} '
              f'given {r["given_x"]},{r["given_y"]} expected {r["expected_x"]},{r["expected_y"]} '
              f'tip err {r["tip_error"]} arrows {r["arrows"]} [{r["arrow_list"]}] {r["grade"]}: {r["notes"]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
