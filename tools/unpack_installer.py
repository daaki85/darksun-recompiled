#!/usr/bin/env python3
"""unpack_installer.py: a game's files taken out of GOG's installer, which is never run.

    unpack_installer.py --which INSTALLER           which game it holds, as the exit code (WHICH below)
    unpack_installer.py INSTALLER --into FOLDER     its files in FOLDER, a new one

For a player whose computer runs no installers without an administrator (Daaki, 2026-12-30). The picker's
"Pick installer" starts it (runtime/build.c's unpack_installer). innoextract, which a release carries in
builder/innoextract/, reads the installer. This adds the two things GOG's installer does beyond placing files:
the starting saves (__support/save), without which the games quit as they start, and DOSBox's settings
(__support/app) go in the game's folder.

The files go into a folder of another name beside FOLDER, and it gets FOLDER's name once every file is in it: a
stopped run leaves no half of a game under the game's name. A FOLDER with something in it is never touched.
Progress is a line at a time, as the builder's ("40% | step 1 of 2: ..."), for the same meter. A fault is
"The unpacking stopped: " and what to do about it.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SIZES = {611408: 'ds1', 634416: 'ds2'}          # DSUN.EXE's, as the program knows the games (runtime/build.c)
WHICH = {'ds1': 10, 'ds2': 11}                  # --which's exit codes: the game, else one of these
NOT_READ, NEITHER_GAME, NO_TOOL = 20, 21, 22
NOT_THE_GAMES = {'tmp', 'app', 'commonappdata'}  # the installer's own pictures, licences and uninstaller
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
MB = 1 << 20


class Stop(Exception):
    """What went wrong, in the player's words."""


def innoextract():
    """The release's own innoextract, a developer's from the setup scripts, or the system's; None: there is none."""
    name = 'innoextract.exe' if os.name == 'nt' else 'innoextract'
    tools = os.path.join(ROOT, 'build', 'builder-tools', *([] if os.name == 'nt' else ['linux']))
    for folder in (ROOT, tools):
        path = os.path.join(folder, 'innoextract', name)
        if os.path.isfile(path):
            return path
    return shutil.which('innoextract')


def contents(tool, installer):
    """[(size, name)] of what INSTALLER holds; None when it can't be read as one."""
    done = subprocess.run([tool, '--list', '--list-sizes', '--silent', '--color=0', '--progress=0', '--', installer],
                          stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=NO_WINDOW)
    if done.returncode:
        log(done.stderr)
        return None
    files = []
    for line in done.stdout.decode('utf-8', 'replace').splitlines():
        size, _, name = line.strip().partition(' ')
        if size.isdigit() and name:
            files.append((int(size), name))
    return files


def game_of(files):
    """The game a list of files holds, by its DSUN.EXE, or None."""
    for size, name in files:
        if name.replace('\\', '/').rsplit('/', 1)[-1].upper() == 'DSUN.EXE' and size in SIZES:
            return SIZES[size]
    return None


def log(said):
    text = said.decode('utf-8', 'replace').strip()
    if text and sys.stderr:                      # (pythonw has none)
        print(text, file=sys.stderr, flush=True)


def which(installer):
    tool = innoextract()
    if not tool:
        return NO_TOOL
    try:
        files = contents(tool, installer)
    except OSError as e:
        log(str(e).encode())
        return NO_TOOL
    return NOT_READ if files is None else WHICH.get(game_of(files), NEITHER_GAME)


def size_of(folder):
    total = 0
    for at, _, names in os.walk(folder):
        for name in names:
            try:
                total += os.path.getsize(os.path.join(at, name))
            except OSError:                      # (just renamed or not there yet)
                pass
    return total


def progress(percent, step, doing, started, *more):
    gone = int(time.monotonic() - started)
    print(' | '.join([f'{percent}%', f'step {step} of 2: {doing}', *more, f'{gone // 60}:{gone % 60:02d} so far']), flush=True)


def extract(tool, installer, folder, total, started):
    """INSTALLER's files in FOLDER, with a progress line twice a second."""
    with tempfile.TemporaryFile() as said:
        run = subprocess.Popen([tool, '--silent', '--color=0', '--progress=0', '--exclude-temp', '--output-dir', folder, '--', installer],
                               stdin=subprocess.DEVNULL, stdout=said, stderr=subprocess.STDOUT, creationflags=NO_WINDOW)
        try:
            while True:
                try:
                    run.wait(0.5)
                    break
                except subprocess.TimeoutExpired:
                    have = min(size_of(folder), total)
                    progress(95 * have // max(total, 1), 1, 'taking out the files', started, f'{have // MB} of {total // MB} MB')
        finally:
            if run.poll() is None:
                run.kill()
                run.wait()
        said.seek(0)
        text = said.read()
    if run.returncode:
        log(text)
        if shutil.disk_usage(folder).free < 4 * MB:
            raise Stop('The disk is full. Make some room and try again.')
        raise Stop('A part of the installer can\'t be read. Download it again from GOG and try again.')


def game_folder(folder, tag):
    """Where in FOLDER the game TAG is: the folder with its DSUN.EXE."""
    for at, folders, names in os.walk(folder):   # (from the top down)
        folders.sort()
        for name in names:
            if name.upper() == 'DSUN.EXE' and SIZES.get(os.path.getsize(os.path.join(at, name))) == tag:
                return at
    raise Stop('The game\'s DSUN.EXE didn\'t come out. An antivirus program may have taken it away.')


def finish(game):
    """What GOG's installer does once the files are placed: its support files copied beside the game's."""
    here = {name.upper() for name in os.listdir(game)}
    for part in ('app', 'save'):
        support = os.path.join(game, '__support', part)
        for name in sorted(os.listdir(support)) if os.path.isdir(support) else []:
            source = os.path.join(support, name)
            if os.path.isfile(source) and name.upper() not in here:
                shutil.copy2(source, os.path.join(game, name))


def rename(old, new):
    """OLD as NEW. An antivirus may be reading the new files, and Windows refuses meanwhile: tried for half a minute."""
    until = time.monotonic() + 30
    while True:
        try:
            if os.path.isdir(new):
                os.rmdir(new)                    # (an empty one: unpack looked)
            os.rename(old, new)
            return
        except PermissionError:
            if os.name != 'nt' or time.monotonic() > until:
                raise
            time.sleep(0.5)


def unpack(installer, folder):
    started = time.monotonic()
    folder = os.path.abspath(folder)
    tool = innoextract()
    if not tool:
        raise Stop('The tool that opens installers is missing from the builder folder. Unzip the release again, whole.')
    if os.path.lexists(folder) and not (os.path.isdir(folder) and not os.listdir(folder)):
        raise Stop(f'{folder} is already there, with something in it. Pick another place.')
    files = contents(tool, installer)
    if files is None:
        raise Stop('That file isn\'t an installer this program can open.')
    tag = game_of(files)
    if not tag:
        raise Stop('That installer holds neither Shattered Lands nor Wake of the Ravager.')
    total = sum(size for size, name in files if not name.startswith('tmp/'))
    parent = os.path.dirname(folder)
    free = shutil.disk_usage(parent).free
    if free < total + 8 * MB:
        raise Stop(f'The game needs {total // MB + 8} MB of room there, and {free // MB} MB is free.')
    progress(0, 1, 'taking out the files', started, f'0 of {total // MB} MB')
    work = f'{folder} unpacking {os.getpid()}'    # (not mkdtemp's: on Windows only its maker could open that, and
    os.mkdir(work)                               #  in a folder that is locked it tries ten thousand names)
    try:
        extract(tool, installer, work, total, started)
        progress(96, 2, 'putting the game together', started)
        game = game_folder(work, tag)
        if game == work:
            for name in os.listdir(work):
                if name.lower() in NOT_THE_GAMES:
                    shutil.rmtree(os.path.join(work, name))
        finish(game)
        rename(game, folder)
        progress(100, 2, 'done', started)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('installer')
    what = ap.add_mutually_exclusive_group(required=True)
    what.add_argument('--which', action='store_true', help='only say which game it holds, as the exit code')
    what.add_argument('--into', metavar='FOLDER', help='the folder to make')
    ap.add_argument('--progress-pipe', action='store_true', help=argparse.SUPPRESS)      # (the program's, as it runs the builder:
    ap.add_argument('--no-pause', action='store_true', help=argparse.SUPPRESS)           #  there is nothing else to print or wait for)
    args = ap.parse_args(argv)
    installer = os.path.abspath(args.installer)
    if args.which:
        return which(installer)
    if sys.stdout and hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    try:
        unpack(installer, args.into)
    except Stop as e:
        print(f'The unpacking stopped: {e}', flush=True)
        return 1
    except OSError as e:
        log(repr(e).encode())
        print(f'The unpacking stopped: The files can\'t be written there ({e.strerror or e}). Pick another place.', flush=True)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
