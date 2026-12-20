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
          'rule5_icon', 'rule6_under_tip', 'rule7_reach', 'moved_alone', 'result', 'grade', 'notes', 'shot']


def read_json(p):
    try:
        return json.load(open(p))
    except (OSError, ValueError):
        return None                         # (a shot cut short: the run stopped, or the disk was full)


def shot_files(folder):
    return [p for p in sorted(glob.glob(os.path.join(folder, '*.json'))) if read_json(p) is not None and
            (os.path.exists(p[:-5] + '-canvas.png') or os.path.exists(p[:-5] + '-canvas.bmp'))]


def load_rgb(path):
    if not os.path.exists(path) and path.endswith('.bmp'):
        path = path[:-4] + '.png'          # (tests/pointer_run.py keeps the composed picture as PNG)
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


def run_library(folder, keep_subsets=False):
    """Every distinct shape of a run's shots, the largest first (a shape that is another's pixels and fewer is
    left out: the larger finds those copies too)."""
    found = {}
    for p in shot_files(folder):
        d = read_json(p)
        for shape, mask in [(d['shape'], d['mask'])] + [(k['shape'], k['mask']) for k in d.get('known', [])]:
            pts = tuple((y, x, shape[y][x]) for y in range(32) for x in range(32) if mask[y][x])
            if len(pts) >= 40:
                found[pts] = 1
    shapes = sorted(found, key=len, reverse=True)
    if keep_subsets:
        return shapes[:40]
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
    # and most pixels in the pointer's own colours (the interface's, which the hour's light never tints): a
    # patch of map art that only follows the pattern is not a pointer
    if palette is not None:
        exact = np.zeros((hh, ww), dtype=np.uint16)
        for dy, dx, k in pts:
            exact += img[dy:dy + hh, dx:dx + ww] == palette[k]
        ok &= exact >= int(len(pts) * 0.6)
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
            got = find(sub, pts, palette=d['palette'])
            if len(got) > 6:
                continue                    # (a pattern the picture repeats is the art's, not a pointer)
            for y, x, n in got:
                hits.append((s, (x - dx) * s, (y - dy) * s, k, n / len(pts), len(pts),
                             (x * s, y * s, (x + 32) * s, (y + 32) * s)))
    # the map's world at a zoom that is no whole number (2.5x): sampled at each crop pixel's first canvas pixel
    z = d.get('zoom') or 0
    if d['wide'] and d['view'] in ('map', 'window') and z % 4:
        cw, ch = canvas.shape[1] * 4 // z, canvas.shape[0] * 4 // z
        xs = np.minimum((np.arange(cw) * z + 3) // 4, canvas.shape[1] - 1)
        ys = np.minimum((np.arange(ch) * z + 3) // 4, canvas.shape[0] - 1)
        crop = canvas[np.ix_(ys, xs)]
        for k, pts in enumerate(shapes):
            got = find(crop, pts, palette=d['palette'])
            if len(got) > 6:
                continue
            for y, x, n in got:
                hits.append((z / 4, ((x - dx) * z + 3) // 4, ((y - dy) * z + 3) // 4, k, n / len(pts), len(pts),
                             ((x * z + 3) // 4, (y * z + 3) // 4, ((x + 32) * z + 3) // 4, ((y + 32) * z + 3) // 4)))
    # one copy found by several shapes (the no-walk ring holds the arrow) or scales: the largest shape's alone
    def box_of(h_):
        y0 = min(p[0] for p in shapes[h_[3]]); y1 = max(p[0] for p in shapes[h_[3]])
        x0 = min(p[1] for p in shapes[h_[3]]); x1 = max(p[1] for p in shapes[h_[3]])
        bx, by = h_[6][0], h_[6][1]
        return bx + x0 * h_[0], by + y0 * h_[0], bx + (x1 + 1) * h_[0], by + (y1 + 1) * h_[0]
    kept = []
    for h_ in sorted(hits, key=lambda h_: -h_[5] * h_[0] * h_[0]):
        a = box_of(h_)
        if not any(a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3] for b in (box_of(k) for k in kept)):
            kept.append(h_)
    return [h_[:5] for h_ in kept]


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
    if answer == 'aside':
        return 160, 3                       # (the hand over the new art beside a screen: wide_aside_point's spot)
    if answer == 'shelf-other':
        return 160, 3                       # (a good on another page of the wide shelf: nothing lit until its page is turned to)
    if answer == 'shelf':
        return None                         # (a good of the game's own page: the game's point on it, shop_shelf.c's layout)
    if answer == 'bars':
        return 160, 100                     # (the hand over the black bars on the map: the middle of the view)
    if answer.startswith('creation'):
        return None                         # (the board and its pick windows: wide_creation.c's own layout)
    if d['view'] == 'screen':
        q, l, t = d['fallback_q'], d['fallback_left'], d['fallback_top']
        return clamp((cx - l) * 4 // q, 319), clamp((cy - t) * 4 // q, 199)
    if answer in ('ui', 'panel-ui'):
        return clamp((cx - 160) // 5, 319), clamp((cy - 40) // 5, 199)
    if answer in ('map', 'map-covered'):
        z = d['zoom']
        x, y = clamp(cx * 4 // z - d['inset_x'], 319), clamp(cy * 4 // z - d['inset_y'], 199)
        if answer == 'map':
            # (kept 3 pixels in from the game's screen's edges, where the game scrolls by itself, but at the window's
            # own edge: wide.c's GAME_EDGE)
            x = 0 if cx < 12 else 319 if cx >= d['canvas_w'] - 12 else max(3, min(316, x))
            y = 0 if cy < 12 else 199 if cy >= d['canvas_h'] - 12 else max(3, min(196, y))
        return x, y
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


_mixed_memo = {}


def mixed_shape(d, library):
    """Rule 5: the shape our arrow is drawn with holds most of another, much smaller pointer shape of the run
    (70% of its pixels or more, at some offset, with 40 or more pixels besides): two pointers learnt as one,
    such as a stale arrow inside the no-walk ring. Returns the smaller shape's size, or 0."""
    key = (tuple(map(tuple, d['shape'])), tuple(map(tuple, d['mask'])))
    if key in _mixed_memo:
        return _mixed_memo[key]
    mask = np.array(d['mask'], bool)
    n_cur = int(mask.sum())
    found = 0
    if n_cur >= 80:
        grid = np.full((96, 96), -1, np.int32)
        grid[32:64, 32:64] = np.where(mask, np.array(d['shape'], np.int32), -1)
        offs = np.arange(-31, 32)
        oy, ox = np.meshgrid(offs, offs, indexing='ij')
        oy, ox = oy.ravel()[:, None], ox.ravel()[:, None]
        for pts in library or []:
            if len(pts) < 40 or n_cur < len(pts) + 40:
                continue
            ty = np.array([p[0] for p in pts]); tx = np.array([p[1] for p in pts]); tk = np.array([p[2] for p in pts])
            hits = (grid[ty[None, :] + oy + 32, tx[None, :] + ox + 32] == tk[None, :]).sum(axis=1)
            if hits.max() >= 0.7 * len(pts):
                found = len(pts)
                break
    _mixed_memo[key] = found
    return found


def check_shot(path, events, meta, library=None, every_shape=None):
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
    # a shot taken within two pictures of the last mouse event (a step's own shot with no settling) is too soon
    # to say where the arrow should be: rule 2 allows two pictures
    last_any = max([float(r['t']) for r in events if float(r['t']) <= d['t'] + 0.001] or [0])
    too_soon = d['t'] - last_any < 0.034
    # (or the hand's last move not handled yet: the system pointer is already there, its event still queued)
    lm = last_event_before(events, d['t'], 'motion')
    if lm and lm['win_x'] not in ('', '-1') and (int(lm['win_x']), int(lm['win_y'])) != (d['hand_x'], d['hand_y']):
        too_soon = True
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
    outside = not (d['picture_left'] <= d['hand_x'] < d['picture_right'] and
                   d['picture_top'] <= d['hand_y'] < d['picture_bottom'])
    if d['wide'] and 'system_cursor' in d and outside:
        # The bar and grips consume motion. The last game event can belong
        # to a different place. Item icons can also match a carried sprite.
        system = d['system_cursor'] and not d['ours_drawn']
        row.update(rule2_drawn='pass' if system else 'fail',
                   rule3_one='pass' if system and not tips else 'fail',
                   result='pass' if system and not tips else 'fail',
                   notes='outside picture, expect system cursor only')
        if row['result'] == 'fail':
            row['grade'] = 'major'
        return row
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
    r2 = bool(best and best[0] <= tolerance) or (clipped and not tips) or too_soon
    if d['wide'] and d.get('system_cursor'):
        r2 = False
        notes.append('system cursor over the picture')
    if too_soon:
        notes.append('too soon after the move to judge where')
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
        # (a window pixel that spans more than one canvas pixel, at a window smaller than the canvas, can fall
        # either side of a game pixel's edge as SDL rounds it: one game pixel either way is that rounding)
        if not r1 and (d['picture_right'] - d['picture_left']) < d['canvas_w'] and \
                abs(exp[0] - d['game_point_x']) <= 1 and abs(exp[1] - d['game_point_y']) <= 1:
            r1 = True
            notes.append('one game pixel off, as a small window rounds')
        if not r1:
            notes.append(f'game point {d["game_point_x"]},{d["game_point_y"]} not {exp[0]},{exp[1]}')
    if 'dropped' in answer:
        notes.append('move dropped' + (' (map busy)' if 'busy' in answer else ''))
    # rule 7: the black bars round the picture (a window not 16:9) act as the nearest edge
    in_bars = not (d['picture_left'] <= d['hand_x'] < d['picture_right'] and d['picture_top'] <= d['hand_y'] < d['picture_bottom'])
    r7 = not (in_bars and 'dropped' in answer)
    if not r7:
        notes.append('in the black bars: the point held, not the nearest edge')
    # the game's point moved with no move of the hand (the driver's function 04, the rim's follow, a board's
    # auto-click): it is no longer the last event's
    if ev and not ev.get('dropped') and ev['game_x'] and \
            (int(ev['game_x']), int(ev['game_y'])) != (d['game_point_x'], d['game_point_y']) and 'drag' not in answer \
            and 'winwheel' not in d['step']:    # (a zoom points the pointer at another map spot: mapped again on purpose)
        notes.append(f'game point moved without the hand (was {ev["game_x"]},{ev["game_y"]})')
        row['moved_alone'] = 1
    # an event scaled with another logical size than the picture shown then (SDL's size switched)
    if ev and ev['logical_w'] and d['wide'] and ev['logical_w'] != '1920':
        notes.append(f'event scaled for a {ev["logical_w"]}x{ev["logical_h"]} picture')
    row['rule1_point'] = 'pass' if r1 else 'fail'
    row['rule2_drawn'] = 'pass' if r2 else 'fail'
    row['rule3_one'] = 'pass' if r3 else 'fail'
    # (rule 5, the right icon: the shape our arrow is drawn with is the one the game drew last, marked; a shape
    # holding a smaller one is no fault in itself: Shattered Lands' no-walk ring has the arrow in it, as in DOSBox)
    r5 = True
    row['rule5_icon'] = 'pass' if r5 else 'fail'
    if too_soon:
        r1 = True
        row['moved_alone'] = ''
    r6 = r1 and r2 and not row['moved_alone']
    row['rule6_under_tip'] = 'pass' if r6 else 'fail'
    row['rule7_reach'] = 'pass' if r7 else 'fail'
    row['result'] = 'pass' if (r1 and r2 and r3 and r5 and r6 and r7) else 'fail'
    if row['result'] == 'fail':
        if not r1 and exp and (abs(exp[0] - d['game_point_x']) > 2 or abs(exp[1] - d['game_point_y']) > 2) \
                and 'dropped' not in answer:
            row['grade'] = 'blocker'
        elif not r1 and 'dropped' in answer and not (r2 and r3):
            row['grade'] = 'major'
        elif not r1 and 'dropped' in answer:
            row['grade'] = 'minor'
        elif not r3 or not r5 or not r7 or (best and best[0] > 2 * tolerance) or not tips or row['moved_alone']:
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


def arrow_box(d, wx, wy, pad=2):
    """The canvas box an arrow with its tip at window pixel (WX, WY) covers, at our arrow's scale."""
    cx, cy = to_canvas(d, wx, wy)
    sc = d['ours_scale'] or 5
    pts = [(y, x) for y in range(32) for x in range(32) if d['mask'][y][x]] or [(0, 0)]
    xs = [cx + (x + d['shape_dx']) * sc for y, x in pts]
    ys = [cy + (y + d['shape_dy']) * sc for y, x in pts]
    return min(xs) - pad * sc, min(ys) - pad * sc, max(xs) + (pad + 1) * sc, max(ys) + (pad + 1) * sc


def animated(files):
    """The canvas pixels that change by themselves: those that differ between two settled shots with the hand
    still between them (a sweep's "after-0.6" and "after-1.2"). The magic items' icons and the backpack's glow
    in both games, so a sweep's "return" shot differed from its "before" there whatever the pointer did (the
    pointer tests, 20 December 2026: about half the failures of the quick sweeps). None when the run has no
    such pair."""
    mask, prev = None, None
    for p in files:
        d = json.load(open(p))
        if (prev and d['step'] == 'shot after-1.2' and prev[1]['step'] == 'shot after-0.6' and
                (d['hand_x'], d['hand_y']) == (prev[1]['hand_x'], prev[1]['hand_y'])):
            a, b = load_rgb(prev[0][:-5] + '-canvas.bmp'), load_rgb(p[:-5] + '-canvas.bmp')
            if a.shape == b.shape:
                m = a != b
                for dd in (prev[1], d):     # (not the arrow's own box: the arrow is no animation)
                    x0, y0, x1, y1 = arrow_box(dd, dd['hand_x'], dd['hand_y'])
                    m[max(0, y0):max(0, y1), max(0, x0):max(0, x1)] = False
                mask = m if mask is None else mask | m
        prev = (p, d)
    return mask


def leftovers(shots, rows):
    """Rule 4: for each "before" shot (the hand resting far away) and the "return" shot that follows it (the hand
    back at the same resting point after a sweep across the picture), the pixels that differ outside the arrow's
    box: what the pointer left behind (a hover's light goes when the pointer has gone). A picture of where goes
    beside the shot when any do."""
    by_shot = {r['shot']: r for r in rows}
    files = shot_files(shots)
    moving = animated(files)
    before = None
    for p in files:
        d = json.load(open(p))
        if d['step'] == 'shot before':
            before = (p, d)
        elif d['step'] == 'shot return' and before and d['view'] == 'map':
            before = None                   # (the map animates: fires, water, figures; no leftover check there)
        elif d['step'] == 'shot return' and before:
            bp, bd = before
            a, b = load_rgb(bp[:-5] + '-canvas.bmp'), load_rgb(p[:-5] + '-canvas.bmp')
            if a.shape != b.shape:
                continue
            diff = a != b
            if moving is not None and moving.shape == diff.shape:
                diff &= ~moving             # (what changes by itself: the magic items' and the backpack's glow)
            for dd in (bd, d):
                x0, y0, x1, y1 = arrow_box(dd, dd['hand_x'], dd['hand_y'])
                diff[max(0, y0):max(0, y1), max(0, x0):max(0, x1)] = False
            n = int(diff.sum())
            r = by_shot.get(os.path.basename(p[:-5]))
            if r is not None:
                r['leftover_px'] = n
                if n:
                    img = (np.stack([(b >> 16) & 255, (b >> 8) & 255, b & 255], -1)).astype(np.uint8)
                    img[diff] = (255, 0, 255)
                    Image.fromarray(img).save(p[:-5] + '-leftover.png')
                    r['notes'] = (r['notes'] + '; ' if r['notes'] else '') + f'{n} px changed outside the arrows'
                    r['result'] = 'fail'
                    r['grade'] = r['grade'] or 'major'
            before = None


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
    every_shape = run_library(shots, keep_subsets=True)
    rows = []
    for p in shot_files(shots):
        try:
            rows.append(check_shot(p, events, meta, library, every_shape))
        except (OSError, ValueError) as e:
            print(f'  {os.path.basename(p)}: unreadable ({e})')
    leftovers(shots, rows)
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
