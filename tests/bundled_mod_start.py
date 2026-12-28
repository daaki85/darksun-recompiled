#!/usr/bin/env python3
"""The Obsidian Edition a release carries, started as RecompLauncher's tile starts it.

    python tests/bundled_mod_start.py <release folder> <the game's folder> <the other game's> <empty data folder>

The mod needs both games: RecompLauncher's setup step has remembered both folders (dsun.ini in the data
folder, written here). With no other Python the Loader could use on the PATH, `dsun --obsidian --game=DIR` with a data folder must:
copy the mod there, open its Loader with the release's own Python (its window needs Tk), have it make the
mod's game, and be started back by it on that game (which then asks whether to build it: the check ends
there, with the Loader's files made beside the question). dsun must still be running, as a launcher takes its end for the
game's, the game's folder must be as it was, and no save may be brought before the question has its answer. Prints what
the logs say and exits 1 otherwise.
"""
import hashlib
import os
import subprocess
import sys
import time
from pathlib import Path

WAIT = 240
STILL = 20  # seconds the mod's files stay as they are: the Loader has made them all
ASKED = 'Nothing is sent anywhere.'  # (the build question's last line)


def digest(folder):
    return {str(p.relative_to(folder)): hashlib.md5(p.read_bytes()).hexdigest() for p in sorted(folder.rglob('*')) if p.is_file()}


def scripts(folder):
    """The Loader's copy of the game's scripts, one of the last files it makes."""
    return any(folder.glob('GPLDAT*.GFF'))


def made(folder):
    """The mod's files so far: each one's size and time."""
    found = {}
    for p in folder.rglob('*'):
        try:
            found[p] = p.stat().st_size, p.stat().st_mtime
        except OSError:  # (one written under another name first)
            pass
    return found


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
    said, start = '', time.time()
    end = start + WAIT
    try:
        while time.time() < end and p.poll() is None and "Obsidian Edition: the mod's files from" not in said:
            time.sleep(1)
            said = text(data / 'dsun.log')
        # (the game's program is up before the Loader has made all its files, 0.3.1)
        files, since, dos = None, time.time(), data / 'obsidian-edition' / 'dos'
        while time.time() < end and p.poll() is None and (ASKED not in said or not scripts(dos) or time.time() - since < STILL):
            time.sleep(1)
            said, now = text(data / 'dsun.log'), made(dos)
            if now != files:
                files, since = now, time.time()
        whole = time.time() - since >= STILL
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
        ('the build question never came up', ASKED in said),
        ("the Loader still made its files", whole),
        ("no copy of the game's scripts by the Loader", scripts(home / 'dos')),
        ('the saves were touched before the question had its answer', not any(
            f.suffix.upper() in ('.SAV', '.GFF') for f in (data / 'saves').glob('*-obsidian/*'))),
        ("the game's folder was changed", digest(game) == before)) if not ok]
    if wrong:
        print("--- the mod's newest files, in seconds after the start")
        for f, (size, when) in sorted(made(home / 'dos').items(), key=lambda one: one[1][1])[-12:]:
            print(f'{when - start:7.0f} {size:10} {f.name}')
        print('\n'.join(wrong), '\n--- loader.log\n' + log[-3000:], '\n--- dsun.log\n' + said[-3000:])
        return 1
    print("the release's Obsidian Edition starts from its own Python, with the game's folder as it was")
    return 0


if __name__ == '__main__':
    sys.exit(main(*(Path(a).resolve() for a in sys.argv[1:5])))
