#!/usr/bin/env python3
"""The game left by its own menu (EXIT TO DOS) must keep the window as the close button does.

dsun.ini gets the window's size and full screen, and the player's own last line, written with no
line end after it, stays whole. Run on Linux under xvfb-run, with the games in game/ds1 and
game/ds2 and the program built with them: python3 tests/quit_window.py [ds1] [ds2]
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
DSUN = Path(os.environ.get('DSUN') or ROOT / 'build' / 'cmake' / 'dsun')
# Around the picture, see runtime/titlebar.h.
GRIP, BAR_H = 5, 28
# To the main menu, then EXIT TO DOS (at the same place in both games).
INPUT = {'ds1': '6:key=ESC 9:key=ESC 12:key=ESC 15:key=ESC 24:move=155,125 25:click=155,125',
         'ds2': '6:key=LSHIFT/500 18:move=155,125 19:click=155,125'}
OWN_LINE = 'mt32roms=/no/such/folder'


def xdotool(*args):
    return subprocess.run(['xdotool', *map(str, args)], capture_output=True, text=True, timeout=5).stdout


def resize(window, width, height):
    """The window at this size, and still so a moment later (on a busy machine the program was still opening its
    window, and put its own size back)."""
    kept = 0
    for _ in range(20):
        if f'Geometry: {width}x{height}' in xdotool('getwindowgeometry', window):
            kept += 1
            if kept == 3:
                return
        else:
            kept = 0
            xdotool('windowsize', window, width, height)
        time.sleep(.5)
    raise SystemExit(f'the window did not take {width}x{height}')


def to_full_screen(window, log_file):
    """F11 pressed until the program says it took it (on a busy machine the window was not up yet to be given the
    keyboard, and the key went nowhere)."""
    for _ in range(10):
        xdotool('windowfocus', window, 'key', 'F11')
        for _ in range(20):
            time.sleep(.1)
            if '[host] full screen on' in log_file.read_text(errors='replace'):
                return
    raise SystemExit('F11 did not give full screen')


def played(game, full_screen):
    """dsun.ini's lines after a run whose window was resized (or made full screen) and that ended by the menu."""
    with tempfile.TemporaryDirectory() as folder:
        program = Path(folder) / 'dsun'      # (dsun.ini is beside the program: a copy has its own)
        shutil.copy2(DSUN, program)
        data = Path(folder) / 'game'
        shutil.copytree(ROOT / 'game' / game, data)
        ini = Path(folder) / 'dsun.ini'
        ini.write_text('window=640x360\nfullscreen=0\n' + OWN_LINE)
        env = {k: v for k, v in os.environ.items() if k not in ('DS_WINDOW', 'DS_FULLSCREEN')}
        env['SDL_AUDIODRIVER'] = 'dummy'
        with open(Path(folder) / 'log.txt', 'w+') as log:
            run = subprocess.Popen([program, '--game', data, '--build', ROOT / 'build' / game, '--input', INPUT[game]],
                                   cwd=folder, env=env, stdout=log, stderr=log)
            try:
                # (SDL can make the window anew for its renderer: one found before that takes no key)
                for _ in range(300):
                    time.sleep(.1)
                    if '[host] renderer' in (Path(folder) / 'log.txt').read_text(errors='replace'):
                        window = xdotool('search', '--pid', run.pid, '--name', 'Dark Sun Recompiled').split()
                        if window:
                            break
                else:
                    raise SystemExit(f'{game}: no window')
                if full_screen:
                    to_full_screen(window[0], Path(folder) / 'log.txt')
                else:
                    resize(window[0], 800 + 2 * GRIP, 450 + BAR_H + GRIP)
                code = run.wait(timeout=60)
            except subprocess.TimeoutExpired:
                log.seek(0)
                raise SystemExit(f'{game}: EXIT TO DOS did not end the program\n{log.read()[-3000:]}')
            finally:
                if run.poll() is None:
                    run.kill()
                    run.wait()
        if code:
            raise SystemExit(f'{game}: the program ended with code {code}')
        return ini.read_text().splitlines()


def main():
    wrong = 0
    for game in sys.argv[1:] or ['ds1', 'ds2']:
        for full_screen, kept in ((False, {'window=800x450', 'fullscreen=0'}), (True, {'fullscreen=1'})):
            lines = played(game, full_screen)
            missing = (kept | {OWN_LINE}) - set(lines)
            print(f'{game}, {"full screen" if full_screen else "resized"}:', 'ok' if not missing else f'no {sorted(missing)} in {lines}')
            wrong += bool(missing)
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
