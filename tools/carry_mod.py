#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --from <the old folder> --to <the other folder> --done <hex>

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).
A file the other folder has already is kept, also one written while this runs, and nothing in the old folder is
changed. It exits with 1, saying why, when a file can't be copied, and none is then; the copy can be run again. It
exits with 3 and copies nothing when a map's test from the area editor was cut short in the older one: the player's
own saves wait in its folder, and its Loader puts them back at its next start (the mod's dsloader/areatest.py).
Copied, that list could be used twice.

All of the files or none, wherever this is stopped:
 1. LIST is written: the old folder, the files to come and the folders to make.
 2. Each file is copied whole under a name of this copy's own beside its place, so on the same drive (#410).
 3. LIST is written again with what each file holds, and each is given its own name, never over another's (#409).
 4. The bytes in --done, dsun's name for the old folder, are added to NOTE. That is the copy done; LIST goes.
A copy that finds a LIST with its folder not in NOTE takes that one back first (undo). NOTE is locked throughout, so
a second dsun waits, and finds the copy done.
"""
import argparse
import hashlib
import json
import os
import re
import secrets
import stat
import sys
import time

from start_mod import inside

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal', 'area-test-saves')
PENDING, WAITS = 'area-test-saves/saves.json', 3    # (the saves to put back; the exit code for them)
LIST, NOTE = 'carrying-over.json', 'carried-over.txt'
OWN_MAPS = ('areas/sl', 'areas/wotr')         # (the player's among the mod's own, which the other folder has)
LOCK_AT, LOCK_WAIT = 1 << 20, 60              # (Windows locks bytes: one far past NOTE's lines, which dsun reads; seconds)


class Changed(OSError):
    """The old folder's files changed as they were copied (the older one is running)."""


class Waits(Exception):
    """The older one has saves of the player's to put back first (PENDING)."""


def path(root, rel):
    return os.path.join(root, *rel.split('/'))


def within(rel):
    """Is REL, from LIST, a path that stays in its folder? (On Linux a save's name may have a colon in it.)"""
    return isinstance(rel, str) and (inside(rel) if os.name == 'nt' else '\0' not in rel and not {'', '.', '..'} & set(rel.split('/')))


def is_file(at):
    try:
        return stat.S_ISREG(os.stat(at).st_mode)
    except (FileNotFoundError, NotADirectoryError):
        return False


def names(folder):
    try:
        return sorted(os.listdir(folder))
    except (FileNotFoundError, NotADirectoryError):
        return []


def theirs(old):
    """The player's files in the mod's folder OLD, as paths from it with forward slashes."""
    out = [name for name in names(old) if name == 'settings.json' or name.startswith('settings.json.bad')] + ['dos/RAVITEMS.GFF']
    def unreadable(error):                    # (os.walk passes over a folder it can't read)
        if not isinstance(error, (FileNotFoundError, NotADirectoryError)):
            raise error
    for top in FOLDERS:
        for folder, dirs, files in os.walk(os.path.join(old, top), onerror=unreadable):
            dirs.sort()
            out += [os.path.relpath(os.path.join(folder, name), old).replace(os.sep, '/') for name in sorted(files)]
    out += [f'{top}/{name}' for top in OWN_MAPS for name in names(path(old, top)) if name.lower().endswith('.json')]
    return [rel for rel in out if not rel.endswith(('.tmp', '.lock')) and is_file(path(old, rel))]


def patiently(do, *args):
    """DO(*ARGS), tried for two seconds on Windows, where a virus scanner holds a file just written for a moment."""
    for left in range(20 if os.name == 'nt' else 0, -1, -1):
        try:
            return do(*args)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.1)


def flush(folder):
    """The names in FOLDER on the disk itself, for a computer that stops (Windows sees to it alone)."""
    if os.name == 'nt':
        return
    fd = os.open(folder, os.O_RDONLY)
    try:
        os.fsync(fd)
    except OSError:                           # (a drive that can't)
        pass
    finally:
        os.close(fd)


def copy(at, to):
    """The file AT copied to TO, a new one, down to the disk, with its time but not its rights (a read-only file
    could not be taken back on Windows); the digest of what it holds."""
    was, held = os.stat(at), hashlib.sha256()
    with open(at, 'rb') as f, open(to, 'xb') as t:
        while part := f.read(1 << 20):
            held.update(part)
            t.write(part)
        t.flush()
        os.fsync(t.fileno())
    try:
        os.utime(to, ns=(was.st_atime_ns, was.st_mtime_ns))
    except OSError:                           # (a drive that keeps no such time)
        pass
    return held.hexdigest()


def digest(at):
    held = hashlib.sha256()
    with open(at, 'rb') as f:
        while part := f.read(1 << 20):
            held.update(part)
    return held.hexdigest()


def put(whole, to):
    """The file WHOLE given the name TO in the same folder; FileExistsError if there is one of that name, however
    lately it came."""
    if os.name == 'nt':
        return patiently(os.rename, whole, to)    # (Windows' own never writes over one)
    try:
        os.link(whole, to)
    except FileExistsError:
        raise
    except OSError as e:                      # (a drive without links, as a memory card's: the system's own way to say it)
        import ctypes
        try:
            rename = ctypes.CDLL(None, use_errno=True).renameat2
        except (AttributeError, OSError):
            raise e from None
        if rename(-100, os.fsencode(whole), -100, os.fsencode(to), 1):    # (AT_FDCWD, RENAME_NOREPLACE)
            error = ctypes.get_errno()
            raise OSError(error, os.strerror(error), to) from None
    else:
        os.unlink(whole)


def remove(at):
    try:
        patiently(os.remove, at)
    except (FileNotFoundError, NotADirectoryError):    # (a file in place of its folder: what the copy failed on)
        pass


def own(token, rel, i, what='new'):
    """This copy's own name (TOKEN's) beside the I-th file REL."""
    return '/'.join(rel.split('/')[:-1] + [f'carrying-{token}-{i}.{what}.tmp'])


def write_list(new, last):
    """LIST: LAST, the copy under way. Its 'from' is the older folder and 'done' its line for NOTE in hex, 'token' what
    tells this copy's own names, 'dirs' the folders to make, 'files' each file and the digest of what is put there (None
    before that is known, and for one that turned out to be another's)."""
    at = os.path.join(new, f"carrying-{last['token']}.tmp")
    with open(at, 'x', encoding='utf-8') as f:
        json.dump(last, f)
        f.flush()
        os.fsync(f.fileno())
    patiently(os.replace, at, os.path.join(new, LIST))
    flush(new)


def read_list(new):
    """LIST as write_list wrote it, or None without one that can be read as such."""
    try:
        with open(os.path.join(new, LIST), encoding='utf-8') as f:
            last = json.load(f)
        good = (isinstance(last['from'], str) and isinstance(last['done'], str) and re.fullmatch('[0-9a-f]{12}', last['token'])
                and all(map(within, [*last['dirs'], *last['files'].keys()])))
    except (FileNotFoundError, ValueError, KeyError, TypeError, AttributeError):
        return None
    return last if good else None


def undo(new, done=()):
    """A copy that stopped part-way (LIST says which) taken back, unless its line is among DONE, NOTE's: each file it
    put in NEW that is still as it put it and still in the older folder, and the folders it made that are empty. The
    older one may have been played since, so what it has now is copied, and a file somebody has changed in NEW stays
    (#395)."""
    for name in names(new):                   # (a LIST that never got its name)
        if re.fullmatch('carrying-[0-9a-f]{12}[.]tmp', name):
            remove(os.path.join(new, name))
    last = read_list(new)
    if not last:
        return
    if last['done'] not in [line.hex() for line in done]:
        for i, (rel, was) in enumerate(last['files'].items()):
            remove(path(new, own(last['token'], rel, i)))
            take_back(path(new, rel), path(new, own(last['token'], rel, i, 'back')), was if is_file(path(last['from'], rel)) else None)
        for rel in reversed(last['dirs']):
            try:
                os.rmdir(path(new, rel))
            except OSError:                   # (another's files are in it, or it never was made)
                pass
    remove(os.path.join(new, LIST))


def take_back(at, back, was):
    """The file AT removed if it holds WAS (a digest; None for one to leave). It is given the name BACK first, out of
    everybody's way, so one written at AT meanwhile is not removed for it; BACK is there already if that was cut off."""
    if not os.path.lexists(back):
        if not (was and is_file(at) and digest(at) == was):
            return
        try:
            patiently(os.rename, at, back)
        except FileNotFoundError:
            return
    if not (was and digest(back) == was):     # (somebody wrote in it just before)
        try:
            return put(back, at)
        except FileExistsError:               # (and once more since: that one stays)
            pass
    remove(back)


def looks(old, rels):
    return [(rel, s.st_size, s.st_mtime_ns) for rel in rels for s in [os.stat(path(old, rel))]]


def carry(old, new, line):
    """Those files copied to the mod's folder NEW where it has none; how many (steps 1 to 3 above)."""
    before = looks(old, theirs(old))
    if os.path.lexists(path(old, PENDING)):   # (after the look: one that comes later is a change)
        raise Waits
    files = {rel: None for rel, *_ in before if not os.path.lexists(path(new, rel))}
    above = {'/'.join(rel.split('/')[:n]) for rel in files for n in range(1, rel.count('/') + 1)}
    last = {'from': os.path.abspath(old), 'done': line.hex(), 'token': secrets.token_hex(6),
            'dirs': sorted(rel for rel in above if not os.path.lexists(path(new, rel))), 'files': files}
    write_list(new, last)
    for rel in last['dirs']:
        os.makedirs(path(new, rel), exist_ok=True)
    held = [copy(path(old, rel), path(new, own(last['token'], rel, i))) for i, rel in enumerate(files)]
    if looks(old, theirs(old)) != before:
        raise Changed(f'{old} changed as it was copied')
    files.update(zip(files, held))
    write_list(new, last)
    for i, rel in enumerate(files):
        whole = path(new, own(last['token'], rel, i))
        try:
            put(whole, path(new, rel))
        except FileExistsError:               # (somebody's, written since: it stays, and is never to be taken back)
            files[rel] = None
            write_list(new, last)
            remove(whole)
    for folder in {os.path.dirname(path(new, rel)) for rel in [*files, *last['dirs']]}:
        flush(folder)
    return sum(was is not None for was in files.values())


def lock(fd):
    """FD's file held by this process alone until it ends; another's let go of first. On a drive that has no locks,
    nothing."""
    import errno
    if os.name == 'nt':
        import msvcrt
        def take():
            os.lseek(fd, LOCK_AT, os.SEEK_SET)
            msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
    else:
        import fcntl
        def take():
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    until = time.monotonic() + LOCK_WAIT
    while True:
        try:
            return take()
        except OSError as e:
            if e.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                return
            if time.monotonic() > until:
                raise
        time.sleep(0.2)


def lines_of(note):
    """The whole lines of NOTE, the open file, and what a stop left of one after them."""
    note.seek(0)
    *lines, cut = note.read().split(b'\n')
    return lines, cut


def finish(note, line):
    """LINE added to NOTE, the open file: whole, or it is as it was."""
    size = note.seek(0, os.SEEK_END)
    text = (b'\n' if lines_of(note)[1] else b'') + line + b'\n'
    try:
        if note.write(text) != len(text):
            raise OSError('no room for the note that the files are copied')
        os.fsync(note.fileno())
    except OSError:
        note.truncate(size)
        raise


def carry_once(old, new, line):
    """The copy, unless NOTE has LINE already; how many files."""
    with open(os.path.join(new, NOTE), 'a+b', buffering=0) as note:
        lock(note.fileno())
        done = lines_of(note)[0]
        undo(new, done)
        if line in done:
            return 0
        for left in (2, 1, 0):
            try:
                n = carry(old, new, line)
                finish(note, line)
                break
            except OSError as e:
                undo(new)
                if not (left and isinstance(e, Changed)):
                    raise
        try:
            remove(os.path.join(new, LIST))
        except OSError:                       # (undo knows by NOTE that it is done)
            pass
        return n


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--from', dest='old', required=True)
    ap.add_argument('--to', dest='new', required=True)
    ap.add_argument('--done', required=True, type=bytes.fromhex, help='the line for carried-over.txt once all is copied, in hex')
    a = ap.parse_args(argv)
    try:
        if not os.path.isdir(a.old):
            raise FileNotFoundError(f'{a.old} is gone')
        os.makedirs(a.new, exist_ok=True)
        n = carry_once(a.old, a.new, a.done)
    except Waits:
        print(f'not copied: {a.old} has saves of the player\'s to put back first ({PENDING})', file=sys.stderr)
        return WAITS
    except OSError as e:
        print(f'not copied: {e}', file=sys.stderr)
        return 1
    print(f'{n} files of the player\'s copied from {a.old} to {a.new}', file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
