#!/usr/bin/env python3
"""One run of the program in a real window for the pointer tests (runtime/pointer_test.h).

Starts Dark Sun Recompiled on an X display (Xvfb, started here when it is not up), in its own copy of the
game's folder, with the pointer trace and the window shots on, optionally loads a save from the mod's
playtest/saves into slot 1 (by clicks at the game's own points, which go round the conversions under test),
then plays the window steps given (--steps, the --input syntax with times counted from the moment the game
is ready). Afterwards tests/pointer_check.py reads the shots folder.

    python3 tests/pointer_run.py --game ds1o --save pens-after-arena --window 1280x720 \\
        --steps "0:winmove=640,360 1:winmove=10,10" --out /tmp/pt/run1

The games come only from the owner's own copies (game/ds1, game/ds2): nothing here downloads anything, and
nothing it writes goes into the repository.
"""
import argparse
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DSUN = os.environ.get('DSUN', os.path.join(ROOT, 'build', 'cmake', 'dsun'))
MOD = os.environ.get('DS_MOD', os.path.join(ROOT, '..', 'darksun-obsidian-edition', 'obsidian-edition'))
SAVES = os.path.join(MOD, '..', 'playtest', 'saves')

# How each game gets from its start to a loaded save, at the game's own points (click= is the game point,
# taken as it is: none of the window's conversions is in the way). Times in seconds from the start.
SETUP = {
    'ds1o': {'menu': '20:key=ESC 24:key=ESC 28:key=ESC 32:key=ESC',
             'load': '40:move=170,109 41:click=170,109 45:move=100,46 46:click=100,46 47:move=253,46 48:click=253,46',
             'ready': 64, 'menu_ready': 40,
             # the roster's NEW to the creation board, a fighter-mage picked (sl-mod-board-spells)
             'board': '40:move=160,90 41:click=160,90 50:rclick=65,55 53:move=130,57 55:click=130,57 58:move=250,45 '
                      '59:click=250,45 62:move=250,106 63:click=250,106', 'board_ready': 70},
    'ds2o': {'menu': '6:key=LSHIFT/500 10:key=LSHIFT/500 14:key=LSHIFT/500 18:key=LSHIFT/500',
             'load': '24:move=159,110 25:click=159,110 29:move=127,46 30:click=127,46 31:move=252,47 32:click=252,47',
             'ready': 50, 'menu_ready': 24,
             'board': '24:move=160,92 25:click=160,92 32:rclick=70,56 34:move=110,57 36:click=110,57 40:move=250,45 '
                      '41:click=250,45 44:move=250,106 45:click=250,106', 'board_ready': 52},
}


def display_up(display):
    n = display.split(':')[1].split('.')[0]
    return os.path.exists(f'/tmp/.X11-unix/X{n}')


def start_display(display, size):
    if display_up(display):
        return
    subprocess.Popen(['Xvfb', display, '-screen', '0', f'{size}x24', '-nolisten', 'tcp'],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    for _ in range(120):                # (Xvfb's first start compiles its keymap: several seconds)
        time.sleep(0.25)
        if display_up(display):
            return
    raise SystemExit(f'no display {display}')


def game_copy(game, work):
    """The game's folder for this run: the big files linked, the rest copied (the game writes there)."""
    src = os.path.realpath(os.path.join(ROOT, 'game', 'ds2' if game.startswith('ds2') else 'ds1'))
    dst = os.path.join(work, 'game')
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    os.makedirs(dst)
    for name in os.listdir(src):
        s = os.path.join(src, name)
        if name in ('game.gog', 'MUSIC', 'cd', '__support') or name.upper().endswith('.FLI') or \
                (os.path.isfile(s) and os.path.getsize(s) > 4 << 20):
            os.symlink(s, os.path.join(dst, name))
        elif os.path.isdir(s):
            shutil.copytree(s, os.path.join(dst, name), symlinks=True)
        else:
            shutil.copy2(s, os.path.join(dst, name))
    return dst


def shrink(folder, older):
    """The program's BMP shots as PNG (the composed picture, exact) and JPEG (the window, for looking at)."""
    from PIL import Image
    now = time.time()
    for name in sorted(os.listdir(folder)):
        p = os.path.join(folder, name)
        if not name.endswith('.bmp') or now - os.path.getmtime(p) < older:
            continue
        try:
            im = Image.open(p).convert('RGB')
            if name.endswith('-window.bmp'):
                im.save(p[:-4] + '.jpg', quality=88)
            else:
                im.save(p[:-4] + '.png', compress_level=6)
            os.remove(p)
        except OSError:
            pass                            # (still being written: next time)


def mod_python(code, *args):
    return subprocess.run([sys.executable, '-c', code, *args], cwd=MOD, capture_output=True, text=True)


def shift(steps, base):
    """--input text with BASE seconds added to each step's time."""
    out = []
    for item in steps.split():
        t, what = item.split(':', 1)
        out.append(f'{float(t) + base:.2f}:{what}')
    return ' '.join(out)


def client_size(window):
    """--window and winresize use outer pixels. DS_WINDOW names the space inside the frame."""
    w, h = map(int, window.split('x'))
    grip, bar = 5, 28  # runtime/titlebar.h
    if w < 320 + 2 * grip or h < 200 + bar + grip:
        raise ValueError('window too small for the minimum 320x200 game area')
    return f'{w - 2 * grip}x{h - bar - grip}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', default='ds1o', choices=['ds1o', 'ds2o', 'ds1', 'ds2'])
    ap.add_argument('--save', help='a save of the mod\'s playtest/saves, loaded into slot 1 first')
    ap.add_argument('--window', default='1280x720', help='outer window size including the title bar and grips')
    ap.add_argument('--full', action='store_true', help='start full screen')
    ap.add_argument('--steps', default='', help='the window steps, times from the moment the game is ready')
    ap.add_argument('--steps-file', help='the steps in a file (one or more per line)')
    ap.add_argument('--out', required=True)
    ap.add_argument('--seconds', type=float, help='how long to run (default: past the last step)')
    ap.add_argument('--display', default=os.environ.get('PT_POINTER_DISPLAY', ':57'))
    ap.add_argument('--screen', default='3440x1440', help='the X screen\'s size when it is started here')
    ap.add_argument('--narrow', action='store_true', help='DS_WIDE=0: the 4:3 picture')
    ap.add_argument('--zoom', type=int, help='the wide map\'s zoom in quarters (8 10 12 16 20)')
    ap.add_argument('--settle', default='0.35', help='seconds from a step to its shot')
    ap.add_argument('--menu', action='store_true', help='stop at the title menu (no save)')
    ap.add_argument('--board', action='store_true', help='the wide creation board (a new character), no save')
    ap.add_argument('--grid', help='NX,NY: a grid of window moves over the whole window, after the steps')
    ap.add_argument('--grid-box', help='X0,Y0,X1,Y1: the grid in this box of the window instead')
    ap.add_argument('--step-gap', type=float, default=0.5, help='seconds between the grid\'s moves')
    ap.add_argument('--env', action='append', default=[], help='NAME=VALUE for the program')
    a = ap.parse_args()

    out = os.path.abspath(a.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(os.path.join(out, 'shots'))
    start_display(a.display, a.screen)
    folder = game_copy(a.game, out)
    setup = SETUP.get(a.game, SETUP['ds1o'])
    base = setup['menu_ready'] if (a.menu or not a.save) else setup['ready']
    script = setup['menu']
    if a.board:
        script += ' ' + setup['board']
        base = setup['board_ready']
    if a.save:
        sd = os.path.join(SAVES, a.save)
        for f in ('SAVE01.SAV', 'CHARSAVE.GFF', 'DARKSAVE.GFF'):
            shutil.copy2(os.path.join(sd, f), folder)
        script += ' ' + setup['load']
    if a.game == 'ds2o':
        for f in os.listdir(folder):
            if f.upper().endswith('.42H'):
                os.remove(os.path.join(folder, f))
        r = mod_python('import sys; from dsloader import ravager; ravager.widen_files(sys.argv[1])', folder)
        if r.returncode:
            raise SystemExit('widening the sheets failed: ' + r.stderr)
    steps = a.steps
    if a.steps_file:
        steps = (steps + ' ' + open(a.steps_file).read().replace('\n', ' ')).strip()
    if a.grid:
        nx, ny = (int(v) for v in a.grid.split(','))
        w, h = (int(v) for v in a.window.split('x'))
        x0, y0, x1, y1 = (int(v) for v in a.grid_box.split(',')) if a.grid_box else (0, 0, w - 1, h - 1)
        t = max([float(x.split(':', 1)[0]) for x in steps.split()] + [-a.step_gap]) + a.step_gap if steps else 0
        grid = []
        for j in range(ny):
            for i in range(nx):
                grid.append(f'{t:.2f}:winmove={x0 + i * (x1 - x0) // max(1, nx - 1)},{y0 + j * (y1 - y0) // max(1, ny - 1)}')
                t += a.step_gap
        steps = (steps + ' ' + ' '.join(grid)).strip()
    if steps:
        script += ' ' + shift(steps, base)
    last = max([float(x.split(':', 1)[0]) for x in script.split()] + [base])
    seconds = a.seconds or last + 3
    cmd = [DSUN, '--seconds', f'{seconds:.1f}', '--input', script]
    if a.game == 'ds1o':
        cmd += ['--game', folder, '--build', os.path.join(ROOT, 'build', 'ds1o'), '--mod', MOD]
    elif a.game == 'ds2o':
        cmd += ['--game', folder, '--build', os.path.join(ROOT, 'build', 'ds2o'), '--cd', os.path.join(MOD, 'dos')]
    else:
        cmd += ['--game', folder, '--build', os.path.join(ROOT, 'build', a.game)]
    env = dict(os.environ, DISPLAY=a.display, SDL_AUDIODRIVER='dummy', DS_WINDOW=client_size(a.window),
               DS_FULLSCREEN='1' if a.full else '0', DS_POINTER_TRACE=os.path.join(out, 'trace.csv'),
               DS_WINDOW_SHOTS=os.path.join(out, 'shots'), DS_SHOT_SETTLE=a.settle)
    env.pop('DS_QUIET', None)
    if a.narrow:
        env['DS_WIDE'] = '0'
    if a.zoom:
        env['DS_WIDE_ZOOM'] = str(a.zoom / 4)      # (the setting is the zoom itself: 2, 2.5, 3, 4 or 5)
    if a.game in ('ds1o', 'ds2o') and 'DS_RULES' not in env:
        mask = ' & ravager.RULES_PORTED' if a.game == 'ds2o' else ''
        r = mod_python('from dsloader import game, launch, ravager; '
                       f'print("%08X" % (game.rules_from_settings(launch.load_settings()){mask}))')
        env['DS_RULES'] = r.stdout.strip() or ('FF3FFBE5' if a.game == 'ds2o' else 'FF3FFFF5')
        env['DS_WIDE_CREATION'] = os.path.join(out, 'creation.bin')
        mod_python('import sys; from dsloader import creationinfo; creationinfo.write(sys.argv[1])', env['DS_WIDE_CREATION'])
    for kv in a.env:
        k, v = kv.split('=', 1)
        env[k] = v
    with open(os.path.join(out, 'run.txt'), 'w') as f:
        f.write(' '.join(cmd) + '\n')
    with open(os.path.join(out, 'dsun.log'), 'w') as log:
        p = subprocess.Popen(cmd, cwd=folder, env=env, stdout=log, stderr=subprocess.STDOUT)
        began = time.time()
        while p.poll() is None:            # (the shots made smaller as they come: a BMP is 8 MB, the PNG a fifth)
            time.sleep(2)
            shrink(os.path.join(out, 'shots'), 1.5)
            if time.time() - began > seconds + 120:
                p.kill()
        shrink(os.path.join(out, 'shots'), 0)
    print(f'{out}: exit {p.returncode}, {len([f for f in os.listdir(os.path.join(out, "shots")) if f.endswith(".json")])} shots')
    return p.returncode


if __name__ == '__main__':
    sys.exit(main())
