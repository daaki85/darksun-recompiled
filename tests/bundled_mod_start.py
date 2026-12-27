#!/usr/bin/env python3
"""The Obsidian Edition a release carries, started as RecompLauncher's tile starts it.

    python tests/bundled_mod_start.py <release folder> <the game's folder> <the other game's> <empty data folder>

The mod needs both games: RecompLauncher's setup step has remembered both folders (dsun.ini in the data
folder, written here). With no other Python the Loader could use on the PATH, `dsun --obsidian --game=DIR` with a data folder must:
copy the mod there, open its Loader with the release's own Python (its window needs Tk), have it make the
mod's game, and be started back by it on that game (which then asks whether to build it: the check ends
there). dsun must still be running, as a launcher takes its end for the game's, and the game's folder must
be as it was. Prints what the logs say and exits 1 otherwise.
"""
import hashlib
import os
import subprocess
import sys
import time
from pathlib import Path

WAIT = 120


def digest(folder):
    return {str(p.relative_to(folder)): hashlib.md5(p.read_bytes()).hexdigest() for p in sorted(folder.rglob('*')) if p.is_file()}


def text(path):
    try:
        return path.read_text(encoding='utf-8', errors='replace')
    except OSError:
        return ''


def main(release, game, other, data):
    before = digest(game)
    ds1, ds2 = (other, game) if (game / 'OBJEX.GFF').exists() else (game, other)
    (data / 'dsun.ini').write_text(f'ds1={ds1}\nds2={ds2}\n', encoding='utf-8')
    env = {k: v for k, v in os.environ.items() if not k.startswith('PYTHON') and k != 'pythonLocation'}
    env.update(RECOMPLAUNCHER_DATA=str(data), SDL_AUDIODRIVER='dummy')
    if os.name == 'nt':
        env['PATH'] = os.path.join(os.environ['SystemRoot'], 'System32')
        env['LOCALAPPDATA'] = str(data)
    dsun = release / ('dsun.exe' if os.name == 'nt' else 'dsun')
    p = subprocess.Popen([str(dsun), '--obsidian', f'--game={game}'], cwd=release, env=env, start_new_session=os.name != 'nt')
    said, end = '', time.time() + WAIT
    try:
        while time.time() < end and p.poll() is None and "Obsidian Edition: the mod's files from" not in said:
            time.sleep(1)
            said = text(data / 'dsun.log')
        # (the game's program is up before the Loader has made all its files, 0.3.1: the saves' folder comes with those)
        while time.time() < end and p.poll() is None and not any((data / 'saves').glob('*-obsidian/CHARSAVE.GFF')):
            time.sleep(1)
        time.sleep(3)
        running = p.poll() is None
    finally:
        if os.name == 'nt':
            subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
        elif p.poll() is None:
            os.killpg(p.pid, 9)
    log = text(data / 'loader.log')
    home = data / 'obsidian-edition'
    wrong = [what for what, ok in (
        ('dsun ended before the Loader did', running),
        ("the Loader never started the game on the mod's files", "Obsidian Edition: the mod's files from " + str(home) in said),
        ("the Loader was not run by the release's own Python", str(release / 'builder' / 'python') in log),
        ('no saves folder for the mod', any((data / 'saves').glob('*-obsidian/CHARSAVE.GFF'))),
        ("the game's folder was changed", digest(game) == before)) if not ok]
    if wrong:
        print('\n'.join(wrong), '\n--- loader.log\n' + log[-3000:], '\n--- dsun.log\n' + said[-3000:])
        return 1
    print("the release's Obsidian Edition starts from its own Python, with the game's folder as it was")
    return 0


if __name__ == '__main__':
    sys.exit(main(*(Path(a).resolve() for a in sys.argv[1:5])))
