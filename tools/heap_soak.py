#!/usr/bin/env python3
"""Cycle inventory and map from a saved game and check OEOpenGraph actually reopens."""
import argparse
import csv
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(args):
    sequel = args.tag.startswith('ds2')
    modded = args.tag.endswith('o')
    game = 'ds2' if sequel else 'ds1'
    mod = args.mod.resolve()
    dest = args.out.resolve()
    dest.mkdir(parents=True, exist_ok=False)
    trace = dest / 'heap.csv'
    log = dest / 'game.log'
    if sequel:
        actions = '6:key=LSHIFT/500 12:move=159,110 13:click=159,110 16:click=127,46 19:click=252,47'
        start = 36
    else:
        actions = ('16:key=ESC 20:key=ESC 24:key=ESC 28:key=ESC '
                   '40:move=166,108 41:click=166,108 45:click=105,46 48:click=252,47')
        start = 65
    if args.route:
        # Actions after loading, before cycling. Times are from game start, as in tests/cases.
        route = args.route.read_text().split()
        if not route or any(float(a.split(':', 1)[0]) < start for a in route):
            raise ValueError(f'route must start at or after {start} s')
        actions += ' ' + ' '.join(route)
        start = float(route[-1].split(':', 1)[0]) + 10
    for i in range(args.cycles):
        t = start + 2 * i * args.delay
        actions += f' {t:.3f}:key=I {t + args.delay:.3f}:key=ESC'
    seconds = start + 2 * args.cycles * args.delay + 2
    with tempfile.TemporaryDirectory(prefix='ds-heap-') as temp:
        folder = Path(temp) / game
        shutil.copytree(ROOT / 'game' / game, folder)
        for name in ('SAVE01.SAV', 'CHARSAVE.GFF', 'DARKSAVE.GFF'):
            shutil.copy2(args.save / name, folder / name)
        if sequel:
            subprocess.run([sys.executable, '-m', 'dsloader.ravager', 'widen' if modded else 'narrow',
                            str(folder)], cwd=mod, check=True)
        cmd = [args.dsun.resolve(), '--headless', '--game', folder, '--build', ROOT / 'build' / args.tag,
               '--input', actions, '--seconds', str(seconds)]
        env = dict(os.environ, DS_CLOCK='1000000000', DS_HEAP_LOG=str(trace), SDL_AUDIODRIVER='dummy')
        if modded:
            cmd += ['--cd', mod / 'dos']
            sys.path.insert(0, str(ROOT / 'tests'))
            import run as suite
            suite.MOD = str(mod)
            env.setdefault('DS_RULES', suite.mod_rules(sequel))
        with log.open('w') as f:
            subprocess.run(cmd, cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT,
                           check=True, timeout=seconds + 60)
    game_log = log.read_text(errors='replace')
    faults = ('no function at', '[sp]', 'unhandled', 'fatal:', 'is not code', 'Stack overflow',
              'not the one this build was lifted from', 'Out of memory')
    if any(fault in game_log for fault in faults) or 'retraces waited on' not in game_log:
        raise ValueError(f'game stopped early or reported a fault; see {log}')
    check_curve(trace, start, args.cycles, args.delay, dest / 'curve.csv')


def check_curve(trace, start, cycles, delay, curve):
    """Count matched close/open pairs in each input interval, including the last one."""
    rows = list(csv.DictReader(trace.open()))
    if not rows:
        raise ValueError('empty heap profile')
    if any(r['op'] in ('alloc', 'realloc') and int(r['size']) and int(r['result'], 16) == 0 for r in rows):
        raise ValueError('a nonzero allocation failed')
    events = [r for r in rows if r['op'] in ('before_close', 'open', 'close') and int(r['us']) >= start * 1e6]
    largest = []
    with curve.open('w') as f:
        f.write('cycle,seconds,region,heap_free,dos_free,largest\n')
        for i in range(cycles):
            end = start + (i + 1) * 2 * delay
            j = 0
            while j < len(events) and int(events[j]['us']) < end * 1e6:
                j += 1
            batch, events = events[:j], events[j:]
            if [r['op'] for r in batch] != ['before_close', 'close', 'open']:
                raise ValueError(f'cycle {i + 1}: expected the map to close and reopen; got {[r["op"] for r in batch]}')
            if any(r['valid'] != '1' for r in batch) or batch[-1]['map'] != '1':
                raise ValueError(f'cycle {i + 1}: invalid heap or map flag')
            r = batch[0]
            piece = max(int(r['heap_largest']), int(r['dos_largest']))
            largest.append(piece)
            f.write(f'{i + 1},{int(r["us"]) / 1e6:.3f},{r["region"]},{r["heap_free"]},{r["dos_free"]},{piece}\n')
    if events or rows[-1]['map'] != '1':
        raise ValueError('map did not remain open')
    print(f'{cycles} map reopenings; largest free piece before inventory: '
          f'first {largest[0]}, min {min(largest)}, max {max(largest)}, last {largest[-1]} bytes')
    if largest[0] != largest[-1] or min(largest) != max(largest):
        raise ValueError(f'largest free piece varied; see {curve}')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('tag', choices=['ds1', 'ds1o', 'ds2', 'ds2o'])
    ap.add_argument('save', type=Path, help='directory holding slot 1 and its two companion GFFs')
    ap.add_argument('out', type=Path, help='new directory for local diagnostic logs')
    ap.add_argument('--dsun', type=Path, default=ROOT / 'build/cmake/dsun')
    ap.add_argument('--mod', type=Path, default=os.environ.get('DS_MOD', '../darksun-obsidian-edition/obsidian-edition'))
    ap.add_argument('--cycles', type=int, default=500)
    ap.add_argument('--delay', type=float, default=1.0, help='seconds between I and Escape')
    ap.add_argument('--route', type=Path, help='optional timed keys and clicks between load and inventory loop')
    args = ap.parse_args()
    if args.cycles < 1 or args.delay < 0.1:
        ap.error('cycles must be positive and delay at least 0.1 s')
    run(args)


if __name__ == '__main__':
    main()
