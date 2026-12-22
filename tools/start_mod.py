#!/usr/bin/env python3
"""start_mod.py: start the Obsidian Edition that came with this program, for `dsun --obsidian`.

    python start_mod.py ds1|ds2|transfer --mod <release>/obsidian-edition --home <data>/obsidian-edition \\
        [--ds1 DIR] [--ds2 DIR] --program <dsun> --log FILE

The mod's Loader writes in its own folder (its settings, the patched copies, named saves, the journal),
and a launcher replaces the release's folder at each update. So the mod runs from a copy in the data
folder (HOME): made at the first start and brought up to date when the release has another version, the
mod's own files alone replaced, whatever the player's Loader wrote there kept.

It then runs the Loader with this Python (on Shattered Lands, ds1, or Wake of the Ravager, ds2, or for the
party transfer between them) and waits for it, so the launcher sees a game running until the Loader's
window closes. The exit code is the Loader's. dsun has named the saves' folder in DS_LOADER_SAVES.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

STAMP = 'came-with-recompiled.json'   # HOME's: the mod's version and the files it was made of


def files_of(root):
    """ROOT's files, as paths from it with forward slashes."""
    out = []
    for folder, dirs, names in os.walk(root):
        dirs[:] = sorted(d for d in dirs if d != '__pycache__')
        rel = os.path.relpath(folder, root)
        out += [(name if rel == '.' else rel.replace(os.sep, '/') + '/' + name) for name in sorted(names)]
    return out


def sync(mod, home):
    """HOME made the mod in MOD, unless it is already. True when files were copied. The stamp is taken
    away first and written last: a copy that stopped part-way is made again at the next start."""
    with open(os.path.join(mod, 'SOURCE.txt'), encoding='utf-8') as f:
        version = f.read()
    stamp = os.path.join(home, STAMP)
    listed = stamp + '.files'                 # (kept through a copy that stops: which files are the mod's)
    try:
        with open(stamp, encoding='utf-8') as f:
            if json.load(f) == version:
                return False
    except (OSError, ValueError):
        pass
    os.makedirs(home, exist_ok=True)
    try:
        with open(listed, encoding='utf-8') as f:
            before = set(json.load(f))
    except (OSError, ValueError):
        before = set()
    if os.path.exists(stamp):
        os.remove(stamp)
    now = files_of(mod)
    with open(listed + '.new', 'w', encoding='utf-8') as f:
        json.dump(sorted(before | set(now)), f)
    os.replace(listed + '.new', listed)
    for rel in now:
        to = os.path.join(home, *rel.split('/'))
        os.makedirs(os.path.dirname(to), exist_ok=True)
        shutil.copyfile(os.path.join(mod, *rel.split('/')), to + '.new')
        os.replace(to + '.new', to)
    for rel in before - set(now):             # (a file the mod no longer has: an old module or layout would still load)
        try:
            os.remove(os.path.join(home, *rel.split('/')))
        except FileNotFoundError:
            pass
    with open(listed + '.new', 'w', encoding='utf-8') as f:
        json.dump(now, f)
    os.replace(listed + '.new', listed)
    with open(stamp, 'w', encoding='utf-8') as f:
        json.dump(version, f)
    return True


def know_folders(home, folders):
    """The Loader's settings told where the games are (FOLDERS: its setting's name to a folder), so its party
    transfer and its other game's button need no folder chosen: only one it has no working folder for, and
    never when its settings can't be read (they may be held for a moment)."""
    path = os.path.join(home, 'settings.json')
    try:
        with open(path, encoding='utf-8') as f:
            settings = json.load(f)
    except FileNotFoundError:
        settings = {}
    except (OSError, ValueError):
        return
    if not isinstance(settings, dict):
        return
    new = {key: os.path.abspath(folder) for key, folder in folders.items()
           if folder and not (isinstance(settings.get(key), str) and os.path.isdir(settings[key]))}
    if new:
        with open(path + '.new', 'w', encoding='utf-8') as f:
            json.dump({**settings, **new}, f, indent=2)
        os.replace(path + '.new', path)


def main(argv=None):
    ap = argparse.ArgumentParser(description='Start the Obsidian Edition that came with this program.')
    ap.add_argument('what', choices=('ds1', 'ds2', 'transfer'))
    ap.add_argument('--mod', required=True)
    ap.add_argument('--home', required=True)
    ap.add_argument('--ds1', help="Shattered Lands' folder")
    ap.add_argument('--ds2', help="Wake of the Ravager's folder")
    ap.add_argument('--program', required=True)
    ap.add_argument('--log', required=True)
    a = ap.parse_args(argv)
    if any(not getattr(a, tag) for tag in (('ds1', 'ds2') if a.what == 'transfer' else (a.what,))):
        ap.error(f"{a.what} needs its game's folder")
    with open(a.log, 'a', encoding='utf-8', errors='replace') as log:
        def say(text):
            log.write(text + '\n')
            log.flush()
        try:
            if sync(a.mod, a.home):
                say(f'The Obsidian Edition copied to {a.home}')
            know_folders(a.home, {'game_dir': a.ds1, 'wotr_dir': a.ds2})
        except OSError as e:
            say(f"The Obsidian Edition couldn't be copied to {a.home}: {e}")
            return 1
        python = [sys.executable] + (['-E'] if sys.flags.ignore_environment else []) + (['-s'] if sys.flags.no_user_site else [])
        cmd = python + ['-m', 'dsloader']
        if a.what == 'transfer':
            cmd += ['transfer', '--game-dir', os.path.abspath(a.ds1), '--ravager', os.path.abspath(a.ds2)]
        else:
            cmd += ['launch', '--ravager' if a.what == 'ds2' else '--game-dir', os.path.abspath(getattr(a, a.what)),
                    '--recompiled', os.path.abspath(a.program)]
        say('Starting: ' + ' '.join(cmd))
        return subprocess.run(cmd, cwd=a.home, stdin=subprocess.DEVNULL, stdout=log, stderr=log).returncode


if __name__ == '__main__':
    sys.exit(main())
