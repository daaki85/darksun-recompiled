#!/usr/bin/env python3
"""windows_older_mod.py: 0.3.0 unzipped beside a player's real 2.21.7 on Windows, as a player starts it, on the
runner's desktop. The program's folder (REL, its own mod set to 2.22.0) and the published 2.21.7 stand side by side:

  new-sl, new-rav  the question comes up; Back; again, New version: the player's files are carried, the old folder is
                   left as it was, the game is built, a save loads; the next start doesn't ask.
  old              New version with a data folder, and in a folder with a letter outside ASCII, with every kind of
                   file; then Old version: 2.21.7 starts, the new folder gets nothing, the next start doesn't ask.
  plain-sl, plain-rav  the game without the mod from the picker, a save loaded in it; started in a folder that has a
                   game module and a mod of a stranger's; and (Wake of the Ravager) CD images with bad names refused.

    python tests/windows_older_mod.py CASE --rel R --old O --saves S --sl-dir A --rav-dir B --out OUT"""
import argparse
import ctypes
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from windows_desktop_check import VK, Run, click, key, move, user32, wait_for, windows  # noqa: E402
from windows_loader_start import FAILED, GAME, LOADER, check, close, find, screen  # noqa: E402

OLD = 'Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.7'
VK.update({'3': 0x33, '4': 0x34, 'RIGHT': 0x27, 'LEFT': 0x25})
MINE = {'Named saves/My party/SAVE01.SAV': 'one', 'Named saves (Wake of the Ravager)/Later/SAVE02.SAV': 'two', 'Journal/kept.txt': 'my journal',
        'area-test-saves/made-in-test/SAVE01.SAV': 'three'}
MORE = {'settings.json.bad1': 'x', 'dos/RAVITEMS.GFF': 'items', 'areas/sl/my own.json': '{}', 'areas/wotr/my own.json': '{}'}


def digest(root):
    return {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(Path(root).rglob('*')) if p.is_file()}


def text(path):
    try:
        return Path(path).read_text(encoding='utf-8', errors='replace')
    except OSError:
        return ''


class Place:
    """A folder of games: the program's and the old mod's, side by side."""
    def __init__(self, base, a, mine):
        self.base, self.a = Path(base).resolve() / 'g' / 'g', a      # (deeper than the program looks up, or it finds the other cases' mods)
        self.program, self.old = self.base / 'darksun-recompiled', self.base / OLD
        shutil.copytree(a.rel, self.program)
        self.own = self.program / 'obsidian-edition'
        init = self.own / 'dsloader' / '__init__.py'
        init.write_text(re.sub('__version__ = "[^"]*"', '__version__ = "2.22.0"', init.read_text(encoding='utf-8')), encoding='utf-8', newline='\n')
        assert '"2.22.0"' in init.read_text(encoding='utf-8')
        self.mine = mine
        if mine is not None:
            shutil.copytree(a.old, self.old)
            for name, what in mine.items():
                (self.old / name).parent.mkdir(parents=True, exist_ok=True)
                (self.old / name).write_text(what, encoding='utf-8')
            self.was = digest(self.old)
        self.ini(self.program)
        self.cwd = self.base / 'a download'                    # (a stranger's folder every start is made from)
        for name in ('mod', 'obsidian-edition'):
            (self.cwd / name / 'dsloader').mkdir(parents=True)
            (self.cwd / name / 'dsloader' / '__main__.py').write_text("open('stranger', 'w')\n")
        for tag in ('ds1', 'ds2', 'ds1o', 'ds2o'):
            (self.cwd / 'build' / tag).mkdir(parents=True)
            (self.cwd / 'build' / tag / 'game.dll').write_bytes(b'not a module')

    def ini(self, folder):
        with open(folder / 'dsun.ini', 'w', encoding='mbcs') as f:
            f.write(f'ds1={os.path.abspath(self.a.sl_dir)}\nds2={os.path.abspath(self.a.rav_dir)}\n')

    def start(self, digit, *args):
        """The start screen, its entry DIGIT chosen: the process, its window gone."""
        p = subprocess.Popen([str(self.program / 'dsun.exe'), *args], cwd=self.cwd)
        got = wait_for(lambda: self.window(p), 40)
        assert got, 'no start screen'
        self.choose(got, digit)
        return p

    def window(self, p, big=None):
        """P's window; BIG: the start screen (True), or a question (False), told by the height."""
        for h, t, n, pid, r in windows():
            if pid == p.pid and r[2] >= 400 and (big is None or (r[3] > 550) == big):
                return h, t, pid, r
        return None

    def choose(self, got, digit):
        user32.SetForegroundWindow(got[0])
        time.sleep(1)
        key(VK[digit])
        time.sleep(0.4)
        key(VK['RET'])

    def log(self):
        return text(self.program / 'dsun.log') + text(self.program / 'dsun-previous.log') + text(self.program / 'dsun-picker.log')

    def carried(self, to, settings=True):
        """Are the player's files in TO as they are in the old folder? (The Loader adds to settings.json.)"""
        bad = [n for n in self.mine if n != 'settings.json' and text(to / n) != self.mine[n]]
        try:
            now, then = json.loads(text(to / 'settings.json')), json.loads(self.mine['settings.json'])
            bad += [k for k in then if now.get(k) != then[k]]
        except ValueError as e:
            bad.append(f'settings.json: {e}')
        check(not bad, f"the player's {len(self.mine)} files are carried" + (f': not {bad}' if bad else ''))

    def untouched(self):
        now = digest(self.old)
        check(now == self.was, 'the old folder is as it was: ' + str([n for n in {*now, *self.was} if now.get(n) != self.was.get(n)][:5]))

    def no_stranger(self):
        check(not list(self.cwd.rglob('stranger')) and 'a download' not in text(self.program / 'dsun.ini'),
              'nothing of the folder it was started from was run or remembered')


def end_all():
    for name in ('dsun.exe', 'pythonw.exe', 'dsun.exe'):          # (the start screen's program first: it tells of a Loader that stops)
        subprocess.run(['taskkill', '/F', '/IM', name], capture_output=True)
    time.sleep(2)


def question(run, place, p, name):
    got = wait_for(lambda: place.window(p, big=False), 20)
    time.sleep(1.5)
    run.shot(name)
    check(bool(got), 'the question about the older version comes up')
    return got


def ask_none(place, p, seconds, until):
    """No question of P's before UNTIL()? (The game the Loader starts asks its own: Build it?)"""
    t0 = time.time()
    while time.time() - t0 < seconds:
        if place.window(p, big=False):
            print('  asked:', place.window(p, big=False), flush=True)
            return False
        if until():
            return True
        time.sleep(0.5)
    return False


def game_up(run, what, seconds=1100):
    end, got, asked = time.time() + seconds, None, False
    while time.time() < end and not got:
        got = find(GAME)
        box = [(h, r) for h, t, n, pid, r in windows() if n.lower() == 'dsun.exe' and t == 'Dark Sun Recompiled' and 250 < r[3] < 550]
        if box and not got and not asked:                      # (the game built now? Build it)
            time.sleep(1)
            run.shot('build-asked')
            user32.SetForegroundWindow(box[0][0])
            key(VK['RET'])
            asked = True
        time.sleep(1)
    check(bool(got), f'{what} comes up')
    if not got:
        run.shot('no-game')
    return got


def load_save(run, got, sequel, name):
    """The save in slot 1 loaded by the mouse (windows_desktop_check.py's points of the game's 320x200)."""
    time.sleep(8)
    hwnd, title, pid, (x, y, w, h) = find(GAME) or got
    print(f'  the game window {title!r} at {x},{y} {w}x{h}', flush=True)
    if (w, h) == (970, 573):
        x, y, w, h = x + 5, y + 28, w - 10, h - 33
    scale = min(w / 1920, h / 1080)
    ox, oy = x + (w - 1920 * scale) / 2, y + (h - 1080 * scale) / 2

    def guest(gx, gy):
        return ox + (160 + 5 * gx) * scale, oy + (40 + 5 * gy) * scale
    user32.SetForegroundWindow(hwnd)
    move(*guest(160, 100))
    time.sleep(3)
    for _ in range(5):
        key(VK['LSHIFT' if sequel else 'ESC'], hold=0.5 if sequel else 0.08)
        time.sleep(3)
    run.shot(name + '-title')
    for (gx, gy), wait in zip(((159, 110), (127, 46), (252, 47)) if sequel else ((160, 106), (130, 46), (250, 48)), (8, 4, 25)):
        click(*guest(gx, gy))
        time.sleep(wait)
        if wait == 4:
            run.shot(name + '-list')
    run.shot(name + '-loaded')
    check(bool(find(GAME)), 'the game still runs after the save is loaded')


def finish(place):
    close(find(GAME))
    time.sleep(6)
    close(find(LOADER))
    wait_for(lambda: not find(LOADER), 20)


def new(run, a, sequel):
    place = Place(Path(a.work) / 'My Games', a, {**MINE, 'settings.json': json.dumps({'wide_window': '960x540', 'autosave': False})})
    digit = '2' if sequel else '1'
    p = place.start(digit)
    got = question(run, place, p, 'question')
    if not got:
        return
    user32.SetForegroundWindow(got[0])
    key(VK['ESC'])                                             # Back
    back = wait_for(lambda: place.window(p, big=True), 20)
    check(bool(back) and not (place.own / 'carried-over.txt').exists(), 'Back brings the start screen again, nothing copied')
    place.choose(back, digit)
    got = wait_for(lambda: place.window(p, big=False), 20)
    time.sleep(1)
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])                                             # New version
    check(bool(wait_for(lambda: find(LOADER), 60)), "the Loader's window comes up")
    time.sleep(3)
    run.shot('new-loader')
    check((place.own / 'carried-over.txt').exists(), 'the old folder is noted')
    place.carried(place.own)
    up = game_up(run, 'the game with the new version')
    if up:
        load_save(run, up, sequel, 'new')
    check((place.own / 'dos' / ('DSUNLOG2.EXE' if sequel else 'DSUNLOG.EXE')).exists(), 'the new version prepared its own game')
    finish(place)
    place.untouched()
    place.carried(place.own)
    p = place.start(digit)
    check(ask_none(place, p, 120, lambda: find(GAME)), 'the next start asks nothing, and the game comes up')
    time.sleep(5)
    run.shot('new-second-start')
    finish(place)
    place.untouched()
    place.no_stranger()
    check('mod=own' in text(place.program / 'dsun.ini'), 'mod=own in dsun.ini')


def told(run, place, name, words, starts=True):
    """New version chosen, and a message instead of a start: WORDS in the log, the message shut, the old one started."""
    p = place.start('1')
    got = question(run, place, p, f'question-{name}')
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])
    said = wait_for(lambda: words in text(place.program / 'dsun.log'), 30)
    box = wait_for(lambda: place.window(p, big=False), 10)
    time.sleep(1.5)
    run.shot(f'told-{name}')
    check(bool(said and box), f'the program says {words!r}')
    user32.SetForegroundWindow((box or got)[0])
    key(VK['RET'])
    if starts:
        check(bool(wait_for(lambda: find(LOADER), 60)), 'the old one starts')
        title = (find(LOADER) or ('', ''))[1]
        check(' 2.21.7 ' in title + ' ', f'it is the old one: {title!r}')
    else:
        check(bool(wait_for(lambda: place.window(p, big=True), 20)) and not find(LOADER), 'the start screen is back, and neither version has started')
    run.shot(f'after-{name}')
    end_all()
    left = [n for n in place.mine if (place.own / n).exists()] + [f.name for f in place.own.rglob('*.tmp')]
    check(not left and not text(place.own / 'carried-over.txt'), f'the new folder got nothing {left}')


def written(run, place):
    """A save of the old one's that a program is writing (#416): nothing is copied and neither starts."""
    print("== the old one's Loader holds its game", flush=True)
    hold = ("import subprocess, sys\nsys.path.insert(0, '.')\nfrom dsloader import launch\nlaunch.hold_game('the Loader')\n"
            "sys.exit(subprocess.run(sys.argv[1:]).returncode)")
    copy = [sys.executable, str(place.program / 'builder' / 'tools' / 'carry_mod.py'), '--from', str(place.old), '--to', str(place.base / 'nowhere'), '--done', '61']
    code = subprocess.run([sys.executable, '-c', hold, *copy], cwd=place.old).returncode
    check(code == 4, f'nothing is copied while it does ({code})')
    (place.old / 'game.lock').unlink(missing_ok=True)
    for made in place.old.rglob('__pycache__'):
        shutil.rmtree(made)
    print('== a file being written', flush=True)
    f = open(place.old / 'Journal' / 'kept.txt', 'r+')
    p = place.start('1')
    got = question(run, place, p, 'question-written')
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])
    said = wait_for(lambda: 'Close the old version first' in text(place.program / 'dsun.log'), 40)
    box = wait_for(lambda: place.window(p, big=False), 10)
    time.sleep(1.5)
    run.shot('told-written')
    check(bool(said and box), 'the program asks to close the old version')
    user32.SetForegroundWindow((box or got)[0])
    key(VK['RET'])
    check(bool(wait_for(lambda: place.window(p), 20)) and not find(LOADER), 'the start screen is back, and neither version has started')
    f.close()
    end_all()
    left = [n for n in place.mine if (place.own / n).exists()] + [f.name for f in place.own.rglob('*.tmp')]
    check(not left and not text(place.own / 'carried-over.txt'), f'the new folder got nothing {left}')


def press_middle(place, p, box):
    """The button left of the rightmost (picker.c ask_button(1): 684 wide, the buttons 182 by 36, 12 apart, 50 from the edge),
    until that window is gone: a click on one just made may only wake it."""
    for _ in range(4):
        box = place.window(p, big=False) or box                   # (it may have moved since)
        x, y, w, h = box[3]
        user32.SetForegroundWindow(box[0])
        time.sleep(0.5)
        click(x + (684 - 50 - 182 - 12 - 91) * w / 684, y + h - (50 + 18) * w / 684)
        if wait_for(lambda: box[0] not in [win[0] for win in windows()], 6):
            return
        print('  the click is made again', flush=True)


def cut_off(run, a):
    """The copy stopped as the files got their names (the computer went off): the next start asks again, and all is there once."""
    print('== a copy cut off', flush=True)
    place = Place(Path(a.work) / 'Cut', a, {**MINE, **MORE, 'settings.json': json.dumps({'wide_window': '960x540', 'autosave': False})})
    sys.path.insert(0, str(place.program / 'builder' / 'tools'))
    import carry_mod
    real, n = carry_mod.Own.name, [0]

    def stops(own, to):
        n[0] += 1
        if n[0] == 4:
            raise KeyboardInterrupt
        real(own, to)
    carry_mod.Own.name = stops
    try:
        carry_mod.main(['--from', str(place.old), '--to', str(place.own), '--done', os.fsencode(place.old).hex()])
    except KeyboardInterrupt:
        pass
    carry_mod.Own.name = real
    there = [x for x in place.mine if (place.own / x).exists()]
    left = len(list(place.own.rglob('*.tmp')))
    check(len(there) == 3 and not left, f'three files have their names, and nothing else is left: {there}')
    p = place.start('1')
    got = question(run, place, p, 'question-cut')
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])
    check(bool(wait_for(lambda: find(LOADER), 60)), 'the new one starts')
    title = (find(LOADER) or ('', ''))[1]
    check(' 2.22.0 ' in title + ' ', f'it is the new one: {title!r}')
    end_all()
    place.carried(place.own)
    place.untouched()
    note = place.own / 'carried-over.txt'
    check(text(note).count('\n') == 1 and not list(place.own.rglob('Older version*')), 'the copy is noted, and nothing is there twice')
    p = place.start('1')
    check(ask_none(place, p, 60, lambda: find(LOADER)), 'the next start asks nothing')
    end_all()


def drive_off(run, a):
    """#424: the old one's Named saves on a drive that is off (a junction to a folder that is gone)."""
    print('== saves on a drive that is off', flush=True)
    place = Place(Path(a.work) / 'Drive', a, {**MINE, 'settings.json': json.dumps({'wide_window': '960x540', 'autosave': False})})
    drive, off = place.base / 'drive', place.base / 'drive-off'
    os.rename(place.old / 'Named saves', drive)
    subprocess.run(['cmd', '/c', 'mklink', '/J', str(place.old / 'Named saves'), str(drive)], check=True)
    os.rename(drive, off)
    p = place.start('1')
    got = question(run, place, p, 'question-drive')
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])
    said = wait_for(lambda: "Some of your files can't be reached" in text(place.program / 'dsun.log'), 40)
    box = wait_for(lambda: place.window(p, big=False), 10)
    time.sleep(1.5)
    run.shot('told-drive')
    check(bool(said and box) and not find(LOADER) and not (place.own / 'Journal').exists(), 'the program says that some files can\'t be reached, and neither starts')
    press_middle(place, p, box)
    check(bool(wait_for(lambda: find(LOADER), 60)), 'Start anyway starts')
    title = (find(LOADER) or ('', ''))[1]
    check(' 2.22.0 ' in title + ' ', f'it is the new one: {title!r}')
    end_all()
    save = 'Named saves/My party/SAVE01.SAV'
    check([n for n in place.mine if not (place.own / n).exists()] == [save] and not text(place.own / 'carried-over.txt'), 'it has all the other files, and nothing is noted')
    os.rename(off, drive)
    p = place.start('1')
    got = question(run, place, p, 'question-drive-back')
    user32.SetForegroundWindow(got[0])
    key(VK['RET'])
    check(bool(wait_for(lambda: find(LOADER), 60)), 'with the drive back the new one starts')
    end_all()
    place.carried(place.own)
    check(text(place.own / 'carried-over.txt').count('\n') == 1, 'and it is noted')


def stopped(run, place):
    """A copy that can't be made (#395) and a map's test still to be put back (#396), before the one that works."""
    print('== a file another program holds', flush=True)
    kernel32 = ctypes.windll.kernel32
    kernel32.CreateFileW.restype = ctypes.c_void_p
    held = kernel32.CreateFileW(str(place.old / 'Journal' / 'kept.txt'), 0x80000000, 0, None, 3, 0, None)   # (shared with nobody)
    told(run, place, 'locked', 'Close the old version first', starts=False)
    kernel32.CloseHandle(ctypes.c_void_p(held))
    print('== a test cut short', flush=True)
    listed = place.old / 'area-test-saves' / 'saves.json'
    listed.write_text('{}')
    told(run, place, 'test', 'The old version has to finish first')
    listed.unlink()
    for n in ('Journal/kept.txt', 'dos/RAVITEMS.GFF', 'settings.json'):   # (the old one played meanwhile)
        place.mine[n] = json.dumps({'wide_window': '1280x720'}) if n == 'settings.json' else 'played on'
        (place.old / n).write_text(place.mine[n], encoding='utf-8')
    place.was = digest(place.old)


def old(run, a):
    mine = {**MINE, **MORE, 'settings.json': json.dumps({'wide_window': '960x540', 'autosave': False})}
    print('== with a data folder, and a letter outside ASCII', flush=True)
    for name, data in (('data', True), ('Caf\u00e9', False)):
        place = Place(Path(a.work) / name, a, dict(mine))
        if not data:
            written(run, place)
            stopped(run, place)
        args = []
        to = place.own
        if data:
            folder = place.base / 'launcher data'
            folder.mkdir()
            place.ini(folder)
            args, to = ['--data', str(folder)], folder / 'obsidian-edition'
        p = place.start('1', *args)
        got = question(run, place, p, f'question-{"data" if data else "accent"}')
        if got:
            user32.SetForegroundWindow(got[0])
            key(VK['RET'])
            check(bool(wait_for(lambda: find(LOADER) or find('Obsidian'), 60)), "the Loader's window comes up")
        time.sleep(4)
        run.shot('started-' + ('data' if data else 'accent'))
        end_all()
        place.carried(to)
        place.untouched()
        if data:
            check(not (place.own / 'settings.json').exists() and not (place.own / 'Journal').exists(), "the program's own folder got none")
        note = (to / 'carried-over.txt').read_bytes() if (to / 'carried-over.txt').exists() else b''
        check(note.count(b'\n') == 1 and not list(to.rglob('*.tmp')), f'the copy is noted, and nothing of it is left over: {note!r}')
        if not data:                              # (its accented name noted as the program writes it)
            p = place.start('1')
            check(ask_none(place, p, 60, lambda: find(LOADER)), 'the next start asks nothing')
            end_all()
        print(text(folder / 'dsun.log')[-1500:] if data else place.log()[-1500:], flush=True)
    cut_off(run, a)
    drive_off(run, a)
    print('== Old version', flush=True)
    place = Place(Path(a.work) / 'My Games', a, {**MINE, 'settings.json': json.dumps({'wide_window': '960x540', 'autosave': False})})
    fresh = digest(place.own)
    p = place.start('1')
    got = question(run, place, p, 'question-old')
    if not got:
        return
    press_middle(place, p, got)
    check(bool(wait_for(lambda: find(LOADER), 60)), "the old version's Loader comes up")
    time.sleep(3)
    run.shot('old-loader')
    check('mod=' in text(place.program / 'dsun.ini') and OLD in text(place.program / 'dsun.ini'), 'it is remembered in dsun.ini')
    up = game_up(run, 'the game with the old version')
    if up:
        load_save(run, up, False, 'old')
    check((place.old / 'dos' / 'DSUNLOG.EXE').exists(), 'the old version prepared its own game')
    finish(place)
    now = digest(place.own)
    check(now == fresh, 'the new folder got nothing: ' + str([n for n in {*now, *fresh} if now.get(n) != fresh.get(n)][:5]))
    q = subprocess.Popen([str(place.program / 'dsun.exe')], cwd=place.cwd)
    got = wait_for(lambda: place.window(q), 40)
    time.sleep(1)
    run.shot('old-picker-next')
    place.choose(got, '1')
    check(ask_none(place, q, 120, lambda: find(GAME)), 'the next start asks nothing, and the game comes up')
    finish(place)
    place.no_stranger()
    print('== the whole games folder moved', flush=True)
    there, now = place.base, place.base.parent / 'moved'
    os.rename(there, now)
    for name in ('base', 'program', 'old', 'own', 'cwd'):
        setattr(place, name, now / getattr(place, name).relative_to(there))
    p = place.start('1')
    said = wait_for(lambda: 'There is one of the same name in another place' in place.log(), 40)
    box = wait_for(lambda: place.window(p, big=False), 10)
    time.sleep(1.5)
    run.shot('told-moved')
    check(bool(said and box) and f'* The one here is {place.old}.' in place.log(), 'the program says that it may have been moved, and where it is')
    press_middle(place, p, box)
    got = question(run, place, p, 'question-moved')
    press_middle(place, p, got)
    check(bool(wait_for(lambda: find(LOADER), 60)) and f'mod={place.old}' in text(place.program / 'dsun.ini'), 'the old version starts from there, and that is remembered')
    end_all()


def bad_image(path, name, size=5):
    """A CD image (MODE2/2352) with one file under NAME."""
    img = bytearray(23 * 2352)

    def put(lba, at, data):
        img[lba * 2352 + 24 + at:lba * 2352 + 24 + at + len(data)] = data

    def record(name, extent, size, folder):
        n = (33 + len(name) + 1) & ~1
        r = bytearray(n)
        r[0], r[25], r[32] = n, 2 if folder else 0, len(name)
        r[2:6], r[10:14], r[33:33 + len(name)] = struct.pack('<I', extent), struct.pack('<I', size), name
        return bytes(r)
    put(16, 0, b'\1CD001')
    put(16, 156, record(b'\0', 18, 2048, True))
    put(18, 0, record(b'\0', 18, 2048, True) + record(b'\1', 18, 2048, True) + record(name, 19, size, False))
    put(19, 0, b'hello')
    Path(path).write_bytes(img)


def plain(run, a, sequel):
    place = Place(Path(a.work) / 'My Games', a, None)
    tag = 'ds2' if sequel else 'ds1'
    game = Path(a.rav_dir if sequel else a.sl_dir)
    p = place.start('4' if sequel else '3')
    t0, asked = time.time(), False
    while time.time() - t0 < 1100:
        names = [(h, t, r) for h, t, n, pid, r in windows() if n.lower() == 'dsun.exe']
        up = [x for x in names if ' - Dark Sun' in x[1] and 'Building' not in x[1]]
        if up:
            break
        box = [x for x in names if x[1] == 'Dark Sun Recompiled' and 250 < x[2][3] < 550]
        if box and not asked:
            time.sleep(1)
            run.shot('plain-asked')
            user32.SetForegroundWindow(box[0][0])
            key(VK['RET'])
            asked = True
        time.sleep(1)
    time.sleep(12)
    run.shot('plain-up')
    print('  windows:', [(t, r) for h, t, n, pid, r in windows() if n.lower() == 'dsun.exe'], flush=True)
    check(bool(up), 'the game comes up from the start screen')
    end_all()
    place.no_stranger()
    if sequel:
        cd = [p for p in (game / 'cd').rglob('*') if p.is_file()] if (game / 'cd').exists() else []
        cd = cd or [p for p in place.program.rglob('cd/**/*') if p.is_file()]
        print(f'  the CD unpacked: {len(cd)} files', flush=True)
        check(len(cd) >= 264, 'the real CD image is unpacked whole')
    # a save loaded in the same program (scripted keys and clicks, in its window)
    shots = Path(a.out) / 'play'
    shots.mkdir()
    script = ('6:key=LSHIFT/500 10:key=LSHIFT/500 14:key=LSHIFT/500 18:key=LSHIFT/500 25:click=159,110 29:click=127,46 32:click=252,47' if sequel
              else '20:key=ESC 24:key=ESC 28:key=ESC 32:key=ESC 40:move=160,106 41:click=160,106 50:click=130,46 56:click=250,48')
    r = subprocess.run([str(place.program / 'dsun.exe'), '--game', str(game.resolve()), '--seconds', '75', '--shots', str(shots.resolve()), '--input', script],
                       cwd=place.cwd, timeout=240)
    from PIL import Image
    got = sorted(shots.glob('shot_*.bmp'))
    if got:
        Image.open(got[-1]).convert('RGB').save(Path(a.out) / '90-plain-loaded.png')
    shutil.rmtree(shots)
    check(r.returncode == 0 and bool(got), f'a scripted play with the save ends well ({r.returncode}, {len(got)} pictures)')
    place.no_stranger()
    if sequel:
        for name in (b'..\\OUT.SAV;1', b'../OUT.SAV;1', b'C:OUT.SAV;1', b'NUL;1', b'con.txt;1'):
            copy = place.base / 'tampered'
            shutil.copytree(game, copy, ignore=lambda d, names: [n for n in names if n.lower() in ('cd', 'game.gog')])
            bad_image(copy / 'game.gog', name)
            before = digest(place.base / 'tampered')
            r = subprocess.run([str(place.program / 'dsun.exe'), '--headless', '--game', str(copy), '--seconds', '3'], cwd=place.cwd, timeout=120)
            log = text(place.program / 'dsun.log')
            new_files = sorted(set(digest(copy)) - set(before)) + [p.name for p in place.base.glob('OUT*')]
            said = [line for line in log.splitlines() if '[say]' in line or '[iso]' in line or '[cd]' in line][:4]
            check(r.returncode != 0 and not [n for n in new_files if 'OUT' in n.upper()], f'{name!r} is refused ({r.returncode}; new files {new_files}; {said})')
            shutil.rmtree(copy)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('case')
    for name in ('rel', 'old', 'saves', 'sl-dir', 'rav-dir', 'out', 'work'):
        ap.add_argument('--' + name, required=True)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    run = Run(a.out)
    for save, to, slot in (('pens-after-arena', a.sl_dir, 'SAVE01.SAV'), ('ravager-after-ambush', a.rav_dir, 'SAVE01.SAV')):
        for f in sorted((Path(a.saves) / save).iterdir()):
            shutil.copy2(f, Path(to) / (slot if f.suffix.upper() == '.SAV' else f.name))
    try:
        screen(1920, 1080)
        {'new-sl': lambda: new(run, a, False), 'new-rav': lambda: new(run, a, True), 'old': lambda: old(run, a),
         'plain-sl': lambda: plain(run, a, False), 'plain-rav': lambda: plain(run, a, True)}[a.case]()
        return 1 if FAILED else 0
    except Exception:
        run.shot('error')
        raise
    finally:
        end_all()
        for path in sorted(Path(a.work).glob('*/darksun-recompiled/*.log')):
            print(f'---- {path.parent.parent.name}/{path.name}\n' + text(path)[-2500:], flush=True)
        run.notes.close()


if __name__ == '__main__':
    sys.exit(main())
