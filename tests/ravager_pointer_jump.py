"""Check the old Ravager arrow after a jump and right click on the desktop.

Run after rav-pointer-jump through the Loader, with its prepared game and
save. Only the counts leave the runner. Keep the frames in a temporary folder.
"""
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile

from pointer_check import arrows_in, load_rgb, read_json, shot_files, to_window
from pointer_run import SETUP, client_size


def check(folder):
    shots = shot_files(folder)
    expected = ['shot start', 'shot jump', 'shot changed', 'shot wait', 'shot away']
    frames = [(p, read_json(p)) for p in shots]
    named = [(p, d) for p, d in frames if d['step'].startswith('shot ')]
    if [d['step'] for p, d in named] != expected:
        raise RuntimeError('Missing a named pointer capture')
    start, jump, changed, wait, away = [d for p, d in named]
    if abs(start['hand_x'] - jump['hand_x']) < 300 or abs(away['hand_x'] - jump['hand_x']) < 300:
        raise RuntimeError('The hand did not jump across the map')
    if changed['mode'] == jump['mode'] or wait['mode'] != changed['mode']:
        raise RuntimeError('The right click did not change and hold the pointer mode')
    if wait['t'] - changed['t'] < 15:
        raise RuntimeError('The wait was too short')
    if any((d['hand_x'], d['hand_y']) != (jump['hand_x'], jump['hand_y']) for d in (changed, wait)):
        raise RuntimeError('The hand moved during the wait')
    for path, d in named:
        if not d['wide'] or d['view'] != 'map' or not d['ours_drawn']:
            raise RuntimeError(f"{d['step']} missed the wide map or its pointer")
        hits = arrows_in(load_rgb(path[:-5] + '-canvas.bmp'), d)
        if len(hits) != 1:
            raise RuntimeError(f"{d['step']} showed {len(hits)} pointers")
        scale, x, y, *_ = hits[0]
        wx, wy = to_window(d, x, y)
        error = max(abs(wx - d['hand_x']), abs(wy - d['hand_y']))
        if scale != 5 or error > scale * (d['picture_right'] - d['picture_left']) / d['canvas_w'] + 1:
            raise RuntimeError(f"{d['step']} misplaced the pointer")
    print(f"Ravager {wait['window_w']}x{wait['window_h']}, one pointer at the hand in all five checks, "
          f"mode {jump['mode']} to {changed['mode']}, held {wait['t'] - changed['t']:.1f}s", flush=True)


def main(program, game, dos, build=None):
    setup = SETUP['ds2o']
    # Move the actual hand. Deliver the button at the game point so that a
    # busy map dropping a window event cannot turn this into a no-click test.
    steps = (setup['menu'] + ' ' + setup['load'] +
             ' 60:winmove=312,225 62:winshot=start 64:winmove=677,433 66:winshot=jump'
             ' 68:rclick=228,132 71:winshot=changed 88:winshot=wait 90:winmove=312,225 92:winshot=away')
    for run in range(1, 4):
        with tempfile.TemporaryDirectory() as folder:
            env = dict(os.environ, DS_GAME='ds2', DS_WINDOW=client_size('1000x700'), DS_FULLSCREEN='0',
                       DS_WIDE_ZOOM='5', DS_WINDOW_SHOTS=folder,
                       DS_POINTER_TRACE=str(Path(folder) / 'trace.csv'))
            cmd = [str(Path(program).resolve()), '--game', str(Path(game).resolve()),
                   '--cd', str(Path(dos).resolve()), '--input', steps, '--seconds', '95']
            if build:
                cmd.extend(['--build', str(Path(build).resolve())])
            log = Path(folder) / 'run.log'
            with log.open('wb') as stream:
                subprocess.run(cmd, cwd=Path(program).resolve().parent, env=env, timeout=180,
                               stdout=stream, stderr=subprocess.STDOUT, check=True)
            if os.name == 'nt':
                log = Path(program).resolve().with_name('dsun.log')
            if re.search(r'pointer was in .*twice|stray copies', log.read_text(errors='replace')):
                raise RuntimeError('The game reported a duplicate pointer')
            print(f'Run {run}', flush=True)
            check(folder)
            subprocess.run([sys.executable, str(Path(__file__).with_name('pointer_trace_check.py')),
                            env['DS_POINTER_TRACE']], check=True)


if __name__ == '__main__':
    main(*sys.argv[1:])
