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
import contextlib
import errno
import hashlib
import itertools
import json
import os
import secrets
import shutil
import subprocess
import sys

STAMP = 'came-with-recompiled.json'   # HOME's: the mod's version and the files it was made of
OWN_MAPS = ('areas/sl', 'areas/wotr')  # (where the area editor puts the player's maps, among the mod's own)


def players(rel):
    """Is REL (a path in the mod's folder) something the Loader writes there for the player? The release has
    none, but a mod started where it is unpacked, without a data folder, leaves them in it."""
    rel = rel.lower()                         # (Windows' names are the same in any case)
    top, name = rel.split('/')[0], rel.split('/')[-1]
    return (top in ('named saves', 'named saves (wake of the ravager)', 'journal', 'area-test-saves', 'crash-logs') or name.startswith('settings.')
            or name.endswith(('.lock', '.log', '.sav')) or rel in ('dos/ravitems.gff', 'carried-over.txt'))


def of_maps(folder):
    return (folder.lower() + '/').startswith(tuple(own + '/' for own in OWN_MAPS))


def is_map(rel):
    return of_maps(rel.rpartition('/')[0]) and rel.lower().endswith('.json')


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


def fitted(front, name, end):
    """FRONT, NAME and END as one name, NAME cut shorter where a drive wouldn't take it: 255 bytes, or letters on Windows."""
    stem, ext = os.path.splitext(name)
    while len(os.fsencode(front + stem + ext + end)) > 250:
        stem, ext = (stem[:-1], ext) if stem else (stem, ext[:-1])
    return front + stem + ext + end


def names_for(rel):
    """The names a file of the player's, REL, may have in the mod's folder, the best first. Its own, then beside another's
    of that name: "Older version - " stands in front, as the Loader's "Replaced - ", since it takes "Page 1 slot 01 -
    ....SAV" for its own copy of that slot, and removes a second one. A map gets an end besides that the mod doesn't load:
    the mods bring maps of their own under the same names, and both would be there."""
    yield rel
    folder, name = rel.rpartition('/')[::2]
    for n in range(1, 1000):
        yield (folder and folder + '/') + fitted(f"Older version{'' if n == 1 else f' {n}'} - ", name, '.kept' if of_maps(folder) else '')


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


def rename(at, to):
    """In one step, and never over another file: Windows' own does that, and Linux where it is asked to."""
    if os.name == 'nt':
        return os.rename(at, to)
    import ctypes
    do = getattr(ctypes.CDLL(None, use_errno=True), 'renameat2', None)
    if not do or do(-100, os.fsencode(at), -100, os.fsencode(to), 1):    # (AT_FDCWD, RENAME_NOREPLACE)
        error = ctypes.get_errno() if do else errno.ENOSYS
        raise OSError(error, os.strerror(error), to)


def move(at, to):
    """The same where the drive has no such step: a second name, then the first removed, or a look just before."""
    try:
        return rename(at, to)
    except OSError as e:
        if os.name == 'nt' or e.errno not in (errno.EINVAL, errno.ENOSYS, errno.ENOTSUP):
            raise
    try:
        os.link(at, to)
    except FileExistsError:
        raise
    except OSError:
        if there(to):
            raise FileExistsError(errno.EEXIST, 'there already', to) from None
        return os.rename(at, to)
    os.remove(at)


@contextlib.contextmanager
def whole(to, mode='xb', put=os.replace):
    """A new file to write, which takes TO's place (PUT) once it is whole. One of a fixed name could be there already, a link
    to a file of the player's (#436)."""
    part = f'{to}.{secrets.token_hex(6)}.new'
    f = open(part, mode, encoding=None if 'b' in mode else 'utf-8')
    try:
        with f:
            yield f
        put(part, to)
    except BaseException:
        with contextlib.suppress(OSError):
            os.remove(part)
        raise


def write(at, what, indent=None):
    with whole(at, 'x') as f:
        json.dump(what, f, indent=indent)


def copy(mod, home, rel, known):
    """The mod's file REL put in HOME, in the place of the one there. Of those only a map may be the player's (KNOWN, make_way)."""
    to = path(home, rel)
    os.makedirs(os.path.dirname(to), exist_ok=True)
    def put(part, to):
        while True:
            make_way(home, rel, known)
            with contextlib.suppress(FileExistsError):    # (one saved there just now)
                return move(part, to)
    if is_map(rel):
        with contextlib.suppress(OSError):
            if digest(to) == digest(path(mod, rel)):
                return
    with whole(to, put=put if is_map(rel) else os.replace) as t, open(path(mod, rel), 'rb') as f:
        shutil.copyfileobj(f, t)


def damaged(mod, home, rel):
    """Is HOME's copy of the mod's file REL gone, or, for the Loader's own code, not the size it was? (An error is no proof
    that a map is gone, which may be the player's own by now.)"""
    try:
        if is_map(rel):
            return not there(path(home, rel))
        size = os.path.getsize(os.path.join(home, *rel.split('/')))
    except OSError:
        return not is_map(rel)
    return rel.endswith('.py') and size != os.path.getsize(os.path.join(mod, *rel.split('/')))


def make_way(home, rel, known):
    """HOME's map REL off its name, for another or for none. It may be the player's, made or changed with the area editor:
    unless it is the mod's own as it came (KNOWN: the digests by name), it is kept beside. It is moved first and looked at
    then, so one that is saved meanwhile is moved too, and one that can't be read is kept."""
    at = path(home, rel)
    aside = os.path.join(os.path.dirname(at), fitted('', os.path.basename(at), f'.{secrets.token_hex(6)}.kept'))
    try:
        move(at, aside)
    except (FileNotFoundError, NotADirectoryError):
        return
    try:
        held = digest(aside)
    except OSError:
        held = None
    if held and held in known.get(rel.lower(), ()):
        return os.remove(aside)
    for name in itertools.islice(names_for(rel), 1, None):
        to = path(home, name)
        with contextlib.suppress(OSError):
            if held and digest(to) == held:
                return os.remove(aside)
        with contextlib.suppress(FileExistsError):
            return move(aside, to)


def sync(mod, home):
    """HOME made the mod in MOD, unless it is already. True when files were copied. The stamp is taken
    away first and written last: a copy that stopped part-way is made again at the next start. In a HOME
    of the same version only the files that are gone or cut short are copied: with one of them missing the
    Loader stopped at every start, and nothing the player did to the download mended it (#344).
    The mod's own files are the mod's: what somebody changed in one goes, but in a map (make_way)."""
    now = files_of(mod)
    version = version_of(mod, now)
    stamp = os.path.join(home, STAMP)
    listed = stamp + '.files'                 # (kept through a copy that stops: which files are the mod's)
    maps = stamp + '.maps'                    # (the mod's own, as its list names them: how each came)
    try:
        with open(maps, encoding='utf-8') as f:
            known = {rel.lower(): list(held) for rel, held in json.load(f).items()}
    except (OSError, ValueError, AttributeError, TypeError):
        known = {}
    try:
        with open(stamp, encoding='utf-8') as f:
            if json.load(f) == version:
                again = [rel for rel in now if damaged(mod, home, rel)]
                for rel in again:
                    copy(mod, home, rel, known)
                return bool(again)
    except (OSError, ValueError):
        pass
    os.makedirs(home, exist_ok=True)
    ours = {rel.lower(): [digest(path(mod, rel))] for rel in files_listed(mod) or () if is_map(rel)}
    known = {rel: known.get(rel, []) + ours.get(rel, []) for rel in {*known, *ours}}
    write(maps, known)
    try:
        with open(listed, encoding='utf-8') as f:
            before = {rel for rel in json.load(f) if inside(rel) and not players(rel)}
    except (OSError, ValueError):
        before = set()
    if os.path.lexists(stamp):
        os.remove(stamp)
    write(listed, sorted(before | set(now)))
    for rel in now:
        copy(mod, home, rel, known)
    theirs = {rel.lower(): rel for rel in now}
    for rel in before - set(now):             # (a file the mod no longer has: an old module or layout would still load)
        with contextlib.suppress(OSError):
            if rel.lower() in theirs and os.path.samefile(path(home, rel), path(home, theirs[rel.lower()])):
                continue                      # (only spelled another way now, on a drive that doesn't tell them apart)
        if is_map(rel):
            make_way(home, rel, known)
        else:
            with contextlib.suppress(FileNotFoundError):
                os.remove(path(home, rel))
    write(listed, now)
    write(maps, ours)
    write(stamp, version)
    return True


def know_folders(home, folders):
    """The Loader's settings told where the games are (FOLDERS: its setting's name to a folder), so its party
    transfer and its other game's button need no folder chosen: only one it has no working folder for, and
    never when its settings can't be read (they may be held for a moment)."""
    at = os.path.join(home, 'settings.json')
    try:
        with open(at, encoding='utf-8') as f:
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
        write(at, {**settings, **new}, 2)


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
