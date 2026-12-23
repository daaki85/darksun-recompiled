#!/usr/bin/env python3
"""Play the fountain ambush and check Ester's Curse against the reduced-memory budget.

Run on Linux under xvfb-run with DS_MOD set to the mod's obsidian-edition folder.
"""
import contextlib
import io
import os
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import time

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build' / 'ds1o'
SHOTS = ROOT / 'build' / 'tests' / 'curse-memory'
MIN_FREE = 2048
# Window points around the 320x240 display, see runtime/titlebar.h.
GRIP, BAR_H = 5, 28
# The measured 567,920 B cutoff was 57,392 B below the ordinary image.
# Deduct it at the cast so a growing helper can use the 2 KB allowance
# without hitting the game's separate startup minimum first.
RESERVE = 57392
LOAD_AMBUSH = ('6:key=ESC 9:key=ESC 12:key=ESC 15:key=ESC 21:click=170,109 '
               '27:click=100,46 31:click=253,46')


def playtest(kit, name, *args):
    saved = sys.argv
    try:
        sys.argv = [str(kit / name), *map(str, args)]
        with contextlib.redirect_stdout(io.StringIO()) as out:
            runpy.run_path(sys.argv[0], run_name='__main__')
        return out.getvalue().splitlines()
    finally:
        sys.argv = saved


def xdotool(*args):
    return subprocess.check_output(['xdotool', *map(str, args)], text=True, timeout=5)


def screenshot(window):
    data = subprocess.check_output(['import', '-window', window, 'png:-'], timeout=5)
    return Image.open(io.BytesIO(data)).convert('RGB').crop((GRIP, BAR_H, GRIP + 320, BAR_H + 240))


def purple(frame):
    """The Curse picture's purple pixels in a frame (several thousand while it plays; the targeting
    pointer has a few dozen, the USE screen a couple of hundred)."""
    pixels = frame.tobytes()
    return sum(r > 110 and b > 125 and r > 1.5 * g and b > 1.6 * g
               for r, g, b in zip(pixels[::3], pixels[1::3], pixels[2::3]))


def move(window, x, y):
    xdotool('mousemove', '--window', window, GRIP + x, BAR_H + (y * 6 + 4) // 5)


def click(window, x, y):
    move(window, x, y)
    time.sleep(.20)
    xdotool('mousedown', 1, 'sleep', .12, 'mouseup', 1)


def press(key):
    """A key held as a hand holds it: half the presses of no length were missed."""
    xdotool('keydown', key, 'sleep', .08, 'keyup', key)


def foes(kit):
    for line in playtest(kit, 'foepos.py'):
        slot, rest = line.split(maxsplit=1)
        name, _, x, y = rest.rsplit(maxsplit=3)
        yield int(slot), name, int(x), int(y)


def cast(kit, process):
    from hostbase import connect
    from dsloader import game, heapcheck, moveback, quicksave

    window = xdotool('search', '--name', 'Dark Sun Recompiled').splitlines()[0]
    xdotool('windowsize', window, 320 + 2 * GRIP, 240 + BAR_H + GRIP, 'windowfocus', window)
    mem = connect(process.pid)
    gd = game.GameData(mem, game.find_data_segment(mem))
    for _ in range(12):
        if gd.region() == 0x29:
            if gd.fight_on():
                break
            click(window, 160, 20)
        time.sleep(.6)
    else:
        screenshot(window).save(SHOTS / 'last-frame.png')
        raise RuntimeError(f'the fountain ambush did not start (region {gd.region():#x})')
    if len(list(foes(kit))) < 10:
        raise RuntimeError('the fountain ambush has too few live opponents')
    # Hold every opponent (Paralyzed) before the map check, on the map or not: the archers just
    # off the screen's right edge, left free, sometimes hit Ester before her turn, and a caster hit
    # before its turn has every spell crossed out on the USE screen for that round (PLAYTESTING.md,
    # "The ambush defeats the party when turns are only passed"). CI saw that run after run.
    held = set()

    def hold_all():
        for slot, _, _, _ in foes(kit):
            if slot not in held:
                playtest(kit, 'foeset.py', slot, 'eff=34')
                held.add(slot)

    hold_all()

    def overhead_open():
        return struct.unpack('<H', mem.read(gd.ds * 16 + heapcheck.MAP_OPEN, 2))[0] == 0

    for opening in (True, False):
        deadline, presses = time.monotonic() + 10, 0
        while overhead_open() != opening:
            if time.monotonic() >= deadline:
                raise RuntimeError(f'the overhead map did not {"open" if opening else "close"}')
            # The encounter may be animating when input first arrives.
            # Check the native flag before sending another M. About one opening in 200 takes no M at all
            # to close it, however often it is pressed, and Escape does (seen here and in CI, 2026-12-18
            # on): not this test's to judge.
            presses += 1
            press('m' if opening or presses <= 3 else 'Escape')
            for _ in range(10):
                time.sleep(.1)
                if overhead_open() == opening:
                    break

    def on_map():
        return struct.unpack('<H', mem.read(gd.ds * 16 + quicksave.SCREEN_IS, 2))[0] == quicksave.ON_MAP

    def end_turn():
        """The member's turn ended by the END menu: Q opens it, E is its END TURN. E goes in only with the
        menu seen up: on the map it opens the Effects screen, and every key after it then does nothing.
        (A click on the figure opened the menu here before; one as the view scrolled missed the figure and
        walked the member instead, the E after it opened Effects, and Ester's second turn never came:
        CI, 2026-12-23.)"""
        if not on_map():
            press('Escape')   # (Effects, the USE screen, or a menu left up)
            time.sleep(.5)
        press('q')
        for _ in range(10):
            time.sleep(.1)
            if not on_map():
                press('e')
                return

    # The turn can still be passing as U is pressed, or Ester was hit before it: the USE screen
    # then opens with every spell crossed out and the press does nothing. Close it, pass her turn
    # and try again in her next one (three times).
    for attempt in range(3):
        for _ in range(40):   # (24 s: the other members' turns passed)
            turn = gd.whose_turn()
            if turn == 2:
                creature = gd.combatant_creature(turn)
                points_offset = (gd.load_seg + moveback.POINTS_SEG) * 16 + moveback.POINTS_OFF
                points, = struct.unpack('<h', mem.read(points_offset + 2 * creature, 2))
                if points >= moveback.STEP:
                    break
            if turn is not None and 0 <= turn <= 3:
                end_turn()
            time.sleep(.6)
        else:
            raise RuntimeError('Ester did not get a combat turn')

        xdotool('key', 'u')
        # Let the USE screen paint and process the hover before the slow press.
        time.sleep(.7)
        use_screen = purple(screenshot(window))
        move(window, 194, 59)
        time.sleep(.6)
        click(window, 194, 59)
        time.sleep(.5)
        aiming = purple(screenshot(window))
        target = next(((x, y) for _, name, x, y in foes(kit)
                       if name == 'Templar' and 0 < x < 320 and 6 < y < 200), None)
        if target is None:
            raise RuntimeError('no visible Templar to target with Curse')
        click(window, target[0], target[1] - 6)
        most = 0
        for _ in range(32):
            frame = screenshot(window)
            seen = purple(frame)
            most = max(most, seen)
            if seen >= 1000:
                sample = heapcheck.sample(mem.read, gd.load_seg)
                frame.save(SHOTS / 'curse.png')
                if sample is None:
                    raise RuntimeError('could not read DOS memory during Curse')
                adjusted = sample.dos_free - RESERVE
                print(f'{sample.dos_free:,} B free at Curse, {adjusted:,} B after the {RESERVE:,} B reserve')
                if adjusted < MIN_FREE:
                    raise RuntimeError(f'need {MIN_FREE:,} B free at Curse after the reserve')
                return
        frame.save(SHOTS / f'last-frame-{attempt + 1}.png')
        # (what the run saw, for a CI log: the screenshots are the game's and stay out of artifacts)
        print(f'attempt {attempt + 1}: frame {frame.size}, turn {gd.whose_turn()}, fight {gd.fight_on()}, '
              f'target {target}, purple with the USE screen up {use_screen}, after picking Curse {aiming}, '
              f'most after the target click {most}', flush=True)
        print(f'  Ester (member {turn}) at {playtest(kit, "memberpos.py", turn)[-1]}; on the map: '
              + ', '.join(f'{name} {x},{y}' for _, name, x, y in foes(kit) if 0 <= x < 320 and 0 <= y < 200),
              flush=True)
        xdotool('key', 'Escape')   # (the USE screen, or the spell's pointer, still up)
        time.sleep(1)
        # A fresh round: her icons come back plain once she has not been hit before her turn.
        for _ in range(10):
            if gd.whose_turn() != 2:
                break
            end_turn()
            time.sleep(1)
        hold_all()   # (guards sent in since the last hold)
    raise RuntimeError('the Curse animation was never seen')


def main():
    mod = Path(os.environ['DS_MOD']).resolve()
    kit = mod.parent / 'playtest'
    if not (mod / 'dos' / 'DSUNLOG.EXE').is_file():
        raise RuntimeError('prepare the mod with tools/build_mod.sh before running this replay')
    sys.path[:0] = [str(kit), str(mod)]
    SHOTS.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='curse-memory-') as directory:
        temp = Path(directory)
        game = temp / 'game'
        shutil.copytree(ROOT / 'game' / 'ds1', game)
        for file in (kit / 'saves' / 'fountain-user').iterdir():
            shutil.copyfile(file, game / file.name)
        os.environ.update(PT_DISPLAY=os.environ['DISPLAY'], PLAYTEST_WORK=str(temp),
                          DS_GAME=str(game), PT_TARGET='recomp')
        cmd = [os.environ.get('DSUN', str(ROOT / 'build' / 'cmake' / 'dsun')),
               '--game', str(game), '--build', str(BUILD), '--cd', str(mod / 'dos'),
               '--input', LOAD_AMBUSH, '--seconds', '150']
        with (SHOTS / 'log.txt').open('w') as log:
            process = subprocess.Popen(cmd, cwd=game, stderr=log,
                                       env=dict(os.environ, SDL_AUDIODRIVER='dummy', DS_WIDE='0', DS_CLOCK='1000000000'))
            try:
                (temp / 'dsun.pid').write_text(str(process.pid))
                time.sleep(53)
                cast(kit, process)
            finally:
                process.kill()
                process.wait()


if __name__ == '__main__':
    main()
