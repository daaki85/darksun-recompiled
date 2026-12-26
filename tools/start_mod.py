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
import errno
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time

STAMP = 'came-with-recompiled.json'   # HOME's: the mod's version and the files it was made of
OWN_MAPS = ('areas/sl', 'areas/wotr')  # (where the area editor puts the player's maps, among the mod's own)


def players(rel):
    """Is REL (a path in the mod's folder) something the Loader writes there for the player? The release has
    none, but a mod started where it is unpacked, without a data folder, leaves them in it."""
    rel = rel.lower()                         # (Windows' names are the same in any case)
    top, name = rel.split('/')[0], rel.split('/')[-1]
    return (top in ('named saves', 'named saves (wake of the ravager)', 'journal', 'area-test-saves', 'crash-logs') or name.startswith('settings.')
            or name.endswith(('.lock', '.log', '.sav')) or rel in ('dos/ravitems.gff', 'carried-over.txt'))


def path(root, rel):
    return os.path.join(root, *rel.split('/'))


def there(at):
    """Is anything called AT? An error is one (os.path.lexists takes a drive that fails for a file that is gone)."""
    try:
        os.lstat(at)
        return True
    except (FileNotFoundError, NotADirectoryError):
        return False


def digest(at):
    held = hashlib.sha256()
    with open(at, 'rb') as f:
        while part := f.read(1 << 20):
            held.update(part)
    return held.hexdigest()


def patiently(do, *args):
    """DO(*ARGS), tried for two seconds on Windows, where a virus scanner holds a file just written for a moment."""
    for left in range(20 if os.name == 'nt' else 0, -1, -1):
        try:
            return do(*args)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.1)


def rename(at, to):
    """In one step, and never over another file: Windows' own does that, and Linux where it is asked to."""
    if os.name == 'nt':
        return os.rename(at, to)
    import ctypes
    do = getattr(ctypes.CDLL(None, use_errno=True), 'renameat2', None)
    if not do or do(-100, os.fsencode(at), -100, os.fsencode(to), 1):    # (AT_FDCWD, RENAME_NOREPLACE)
        error = ctypes.get_errno() if do else errno.ENOSYS
        raise OSError(error, os.strerror(error), to)


def names_for(rel):
    """The names a file of the player's, REL, may have in the mod's folder, the best first. Its own, then beside another's
    of that name: "Older version - " stands in front, as the Loader's "Replaced - ", since it takes "Page 1 slot 01 -
    ....SAV" for its own copy of that slot, and removes a second one. A map gets an end besides that the mod doesn't load:
    the mods bring maps of their own under the same names, and both would be there."""
    yield rel
    folder, name = rel.rpartition('/')[::2]
    for n in range(1, 1000):
        yield (folder and folder + '/') + f"Older version{'' if n == 1 else f' {n}'} - {name}" + ('.kept' if folder in OWN_MAPS else '')


def inside(rel):
    """Is REL, a line of a list of files, a path that stays in the folder it is from, on Linux and Windows alike? No
    "..", drive, backslash or absolute path, nor a part of dots and spaces alone, which Windows shortens."""
    return isinstance(rel, str) and not set(rel) & set('\\:\0') and all(part.strip(' .') for part in rel.split('/'))


def files_listed(root):
    """The files that the mod's own list, FILES.txt, names in ROOT (tools/fetch_mod.sh), or None without one."""
    try:
        with open(os.path.join(root, 'FILES.txt'), encoding='utf-8') as f:
            return [rel for rel in f.read().splitlines()
                    if inside(rel) and not players(rel) and os.path.isfile(os.path.join(root, *rel.split('/')))]
    except (OSError, ValueError):
        return None


def files_of(root):
    """The files the mod in ROOT is made of, as paths from it with forward slashes: those its list names, or without one
    all that is there but the player's own."""
    listed = files_listed(root)
    if listed is not None:
        return listed
    out = []
    for folder, dirs, names in os.walk(root):
        dirs[:] = sorted(d for d in dirs if d != '__pycache__')
        rel = os.path.relpath(folder, root)
        out += [(name if rel == '.' else rel.replace(os.sep, '/') + '/' + name) for name in sorted(names)]
    return [rel for rel in out if not players(rel)]


def version_of(mod, files):
    """What tells one release's mod from another's: its SOURCE.txt, or without one its files and their sizes."""
    try:
        with open(os.path.join(mod, 'SOURCE.txt'), encoding='utf-8') as f:
            return f.read()
    except FileNotFoundError:
        return [[rel, os.path.getsize(os.path.join(mod, *rel.split('/')))] for rel in files]


def copy(mod, home, rel):
    to = os.path.join(home, *rel.split('/'))
    os.makedirs(os.path.dirname(to), exist_ok=True)
    shutil.copyfile(os.path.join(mod, *rel.split('/')), to + '.new')
    os.replace(to + '.new', to)


def damaged(mod, home, rel):
    """Is HOME's copy of the mod's file REL gone, or, for the Loader's own code, not the size it was?"""
    try:
        size = os.path.getsize(os.path.join(home, *rel.split('/')))
    except OSError:
        return True
    return rel.endswith('.py') and size != os.path.getsize(os.path.join(mod, *rel.split('/')))


def is_map(rel):
    return rel.rpartition('/')[0] in OWN_MAPS and rel.lower().endswith('.json')


def make_way(home, rel, known, coming=None):
    """HOME's file REL is about to be written over, with the file COMING, or removed. A map may be the player's, made or
    changed with the area editor: unless it is the mod's own as it came (KNOWN: the digests by name), it is kept beside."""
    at = path(home, rel)
    if not is_map(rel) or not os.path.isfile(at):
        return
    held = digest(at)
    if held in known.get(rel, ()) or coming and digest(coming) == held:
        return
    for name in list(names_for(rel))[1:]:
        try:
            return patiently(rename, at, path(home, name))
        except FileExistsError:
            pass


def write(at, what):
    with open(at + '.new', 'w', encoding='utf-8') as f:
        json.dump(what, f)
    os.replace(at + '.new', at)


def sync(mod, home):
    """HOME made the mod in MOD, unless it is already. True when files were copied. The stamp is taken
    away first and written last: a copy that stopped part-way is made again at the next start. In a HOME
    of the same version only the files that are gone or cut short are copied: with one of them missing the
    Loader stopped at every start, and nothing the player did to the download mended it (#344)."""
    now = files_of(mod)
    version = version_of(mod, now)
    stamp = os.path.join(home, STAMP)
    listed = stamp + '.files'                 # (kept through a copy that stops: which files are the mod's)
    try:
        with open(stamp, encoding='utf-8') as f:
            if json.load(f) == version:
                again = [rel for rel in now if damaged(mod, home, rel)]
                for rel in again:
                    copy(mod, home, rel)
                return bool(again)
    except (OSError, ValueError):
        pass
    os.makedirs(home, exist_ok=True)
    maps = stamp + '.maps'                    # (the mod's own, as its list names them: how each came)
    try:
        with open(maps, encoding='utf-8') as f:
            known = {rel: list(held) for rel, held in json.load(f).items()}
    except (OSError, ValueError, AttributeError, TypeError):
        known = {}
    ours = {rel: [digest(path(mod, rel))] for rel in files_listed(mod) or () if is_map(rel)}
    known = {rel: known.get(rel, []) + ours.get(rel, []) for rel in {*known, *ours}}
    write(maps, known)
    try:
        with open(listed, encoding='utf-8') as f:
            before = {rel for rel in json.load(f) if inside(rel) and not players(rel)}
    except (OSError, ValueError):
        before = set()
    if os.path.exists(stamp):
        os.remove(stamp)
    write(listed, sorted(before | set(now)))
    for rel in now:
        make_way(home, rel, known, path(mod, rel))
        copy(mod, home, rel)
    for rel in before - set(now):             # (a file the mod no longer has: an old module or layout would still load)
        make_way(home, rel, known)
        try:
            os.remove(path(home, rel))
        except FileNotFoundError:
            pass
    write(listed, now)
    write(maps, ours)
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
