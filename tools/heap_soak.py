#!/usr/bin/env python3
"""Cycle inventory and map from a saved game and check OEOpenGraph actually reopens."""
import argparse
import csv
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib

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
    route = tomllib.loads(args.route.read_text()) if args.route else {}
    if args.tag not in route.get('tags', [args.tag]):
        raise ValueError(f'{args.route} does not cover {args.tag}')
    slot = route.get('slot', 1)
    row = 46 + 11 * (slot - 1)
    if sequel:
        actions = ['6:key=LSHIFT/800 10:key=LSHIFT/800 15:key=LSHIFT/800 '
                   f'22:move=159,110 23:click=159,110 26:move=127,{row} 27:click=127,{row} '
                   '30:move=252,47 31:click=252,47']
        start = 50
    else:
        actions = ['16:key=ESC 20:key=ESC 24:key=ESC 28:key=ESC '
                   f'40:move=166,108 41:click=166,108 45:click=105,{row} 48:click=252,47']
        start = 65
    phases = route.get('phase', [{}])
    if args.cycles < len(phases):
        raise ValueError('each phase needs at least one cycle')
    windows = []
    for index, phase in enumerate(phases):
        last = 0
        for token in phase.get('input', '').split():
            relative, action = token.split(':', 1)
            delta = float(relative)
            if not math.isfinite(delta) or delta < last:
                raise ValueError(f'out-of-order action {token}')
            actions.append(f'{start + delta:.3f}:{action}')
            last = delta
        start += last + phase.get('settle', 0)
        cycles = args.cycles // len(phases) + (index < args.cycles % len(phases))
        attempts = cycles + args.extra_attempts
        for i in range(attempts):
            t = start + 2 * i * args.delay
            actions.extend([f'{t:.3f}:key=I', f'{t + args.delay:.3f}:key=ESC'])
        last_escape = start + (2 * attempts - 1) * args.delay
        end = start + 2 * attempts * args.delay + 2
        windows.append((start, cycles, last_escape, end, phase))
        start = end + 2
    seconds = end
    with tempfile.TemporaryDirectory(prefix='ds-heap-') as temp:
        folder = Path(temp) / game
        shutil.copytree(ROOT / 'game' / game, folder)
        for name in ('SAVE01.SAV', 'CHARSAVE.GFF', 'DARKSAVE.GFF'):
            shutil.copy2(args.save / name, folder / name)
        # The sequel's load window expects earlier slots to exist. The cabinet
        # fixture was saved in slot four; its companion GFF holds that slot's state.
        for n in range(2, slot + 1):
            shutil.copy2(args.save / 'SAVE01.SAV', folder / f'SAVE{n:02}.SAV')
        for n, fixture in route.get('slots', {}).items():
            shutil.copy2(args.save.parent / fixture / 'SAVE01.SAV', folder / f'SAVE{int(n):02}.SAV')
        if sequel:
            subprocess.run([sys.executable, '-m', 'dsloader.ravager', 'widen' if modded else 'narrow',
                            str(folder)], cwd=mod, check=True)
        cmd = [args.dsun.resolve(), '--headless', '--game', folder, '--build', ROOT / 'build' / args.tag,
               '--input', ' '.join(actions), '--seconds', str(seconds)]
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
    for index, (start, cycles, last_escape, end, phase) in enumerate(windows, 1):
        curve = dest / ('curve.csv' if len(windows) == 1 else f'curve-{index}.csv')
        check_curve(trace, start, cycles, last_escape, curve, end=end,
                    region=phase.get('region', args.region), combat=phase.get('combat'))


def check_curve(trace, start, cycles, last_escape, curve, end=math.inf, region=None, combat=None):
    """Check actual transitions in each scheduled round trip. Stream long traces."""
    states = ['before_close', 'close', 'open']
    pieces = []
    step = 0
    last_open = 0
    last = None
    with trace.open() as source, curve.open('w', newline='') as out:
        writer = csv.writer(out)
        writer.writerow(['cycle', 'seconds', 'region', 'heap_free', 'dos_free', 'largest'])
        for row in csv.DictReader(source):
            if row['valid'] != '1':
                raise ValueError(f'invalid heap or MCB chain at {row["us"]} us')
            if row['op'] in ('alloc', 'realloc') and int(row['size']) and int(row['result'], 16) == 0:
                raise ValueError(f'allocation failed at {row["us"]} us')
            t = int(row['us']) / 1e6
            if not start <= t <= end:
                continue
            last = row
            if row['op'] not in states:
                continue
            cycle = step // 3
            if row['op'] != states[step % 3] or row['map'] != ('0' if row['op'] == 'close' else '1'):
                raise ValueError(f'cycle {cycle + 1}, {t} s: unexpected {row["op"]}, map={row["map"]}')
            if region is not None and int(row['region']) != region:
                raise ValueError(f'cycle {cycle + 1}: expected region {region}, got {row["region"]}')
            if row['op'] == 'open':
                last_open = t
            if row['op'] == 'before_close':
                if combat is not None and bool(int(row['combat'])) != combat:
                    raise ValueError(f'cycle {cycle + 1}: unexpected combat state {row["combat"]}')
                piece = max(int(row['heap_largest']), int(row['dos_largest']))
                pieces.append(piece)
                writer.writerow([cycle + 1, f'{t:.3f}', row['region'], row['heap_free'], row['dos_free'], piece])
            step += 1
    if step % 3 or step // 3 < cycles or last_open < last_escape or not last or last['map'] != '1':
        raise ValueError(f'{step // 3}/{cycles} verified round trips; check the last map state')
    print(f'{len(pieces)} verified map reopenings; largest free piece before inventory: '
          f'first {pieces[0]}, min {min(pieces)}, max {max(pieces)}, last {pieces[-1]} bytes')
    # The first close samples the loaded save. The next close is the first to sample
    # a completed inventory trip (Ravager with the mod gives one KiB back on it).
    if pieces[-1] < pieces[0] or len(set(pieces[1:])) > 1:
        raise ValueError(f'largest free piece did not stabilize after the first reopen; see {curve}')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('tag', choices=['ds1', 'ds1o', 'ds2', 'ds2o'])
    ap.add_argument('save', type=Path, help='directory holding slot 1 and its two companion GFFs')
    ap.add_argument('out', type=Path, help='new directory for local diagnostic logs')
    ap.add_argument('--dsun', type=Path, default=ROOT / 'build/cmake/dsun')
    ap.add_argument('--mod', type=Path, default=os.environ.get('DS_MOD', '../darksun-obsidian-edition/obsidian-edition'))
    ap.add_argument('--cycles', type=int, default=500)
    ap.add_argument('--extra-attempts', type=int, default=0, help='allow additional input pairs on slower hosts; only completed guest transitions count')
    ap.add_argument('--delay', type=float, default=1.0, help='seconds between I and Escape')
    ap.add_argument('--region', type=lambda s: int(s, 0), help='expected region during the inventory loop')
    ap.add_argument('--route', type=Path, help='TOML itinerary with timed actions and expected state per phase')
    args = ap.parse_args()
    if args.cycles < 1 or args.extra_attempts < 0 or not math.isfinite(args.delay) or args.delay < 0.1:
        ap.error('cycles must be positive and delay at least 0.1 s')
    run(args)


if __name__ == '__main__':
    main()
