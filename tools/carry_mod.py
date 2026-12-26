#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --to <the new folder> [--from <the old folder> --done <hex>]

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).

What holds at every moment, wherever this is stopped and whatever other programs write meanwhile:
 A. The old folder is only read.
 B. In the new folder this makes folders, and writes, renames and removes nothing but its own files (own, PREPARING,
    READY, NOTE). A file of the player's gets its name there in one step (put), whole, and only if the name is free.
    Nothing ever takes one back, so there is no question whose a file is.
 C. No file of the player's gets its name before all of them are whole on that drive, each as the old folder had it
    at one moment when nobody was writing it. Until then a stop leaves nothing, and the copy starts afresh (clear).
 D. From then on (READY has its name) the copy is decided. A stop or an error only puts off the rest: the next run, or
    dsun's next start, goes on from there (place), before either version starts, and the old folder is not asked again.
    What can't be put in place yet, as on a drive that is off, stays whole and is tried at every start; the player may
    start without it.
 E. This removes no bytes of the player's that the new folder doesn't have in place: a file whose name is another's
    already is kept beside that one, as "Older version - ...", unless the two are the same. (In front, as the Loader's
    "Replaced - ": it takes "Page 1 slot 01 - ....SAV" for its own copy of that slot, and removes a second one. But for
    a map: the mods bring maps of their own under the same names, and a second one would be loaded beside the first.)
 F. NOTE has the old folder's line only once every file is in place, or was and somebody removed it. A line cut off is
    none.
The steps are prepare (up to READY) and place. NOTE is locked throughout, so a second dsun waits, and finds it done.

--done is dsun's name for the old folder, as bytes. Without --from only a copy that is decided is gone on with. The
exit codes: 0 done; 1 not copied, nothing is changed; 3 the same, since a map's test from the area editor was cut short
in the old one: the player's own saves wait in its folder, and its Loader puts them back at its next start (the mod's
dsloader/areatest.py); 4 the same, since a program is writing there, or plays the old one; 5 decided but not all in place.
"""
import argparse
import contextlib
import errno
import hashlib
import json
import os
import re
import secrets
import signal
import stat
import sys
import time

from start_mod import inside

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal', 'area-test-saves')
PENDING = 'area-test-saves/saves.json'        # (the saves an old one is to put back)
OWN_MAPS = ('areas/sl', 'areas/wotr')         # (the player's among the mod's own, which the new folder has)
PREPARING, READY, NOTE = 'carrying-over.json', 'carrying-over-ready.json', 'carried-over.txt'
GAME_LOCK = 'game.lock'                       # (the old Loader's, held while it plays: its launch.GAME_LOCK)
LOCK_AT, LOCK_WAIT = 1 << 20, 60              # (Windows locks bytes: the Loader's own place, far past a file's lines; seconds)
TRIES, PAUSE = 5, 1                           # (for a file that is being written: a save takes a moment)


class NotCopied(OSError):
    """Nothing is copied, and nothing is changed."""
    code = 1


class Waits(NotCopied):
    code = 3


class Busy(NotCopied):
    code = 4


class Unfinished(OSError):
    """The copy is decided, but not all files are in place."""
    code = 5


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


def there(at):
    """Is anything called AT? An error is one (os.path.lexists takes a drive that fails for a file that is gone)."""
    try:
        os.lstat(at)
        return True
    except (FileNotFoundError, NotADirectoryError):
        return False


def names(folder):
    try:
        return sorted(os.listdir(folder))
    except (FileNotFoundError, NotADirectoryError):
        return []


def walk(root, top):
    """The files under ROOT's folder TOP, as paths from ROOT with forward slashes. A folder may be a link, but one that
    leads back up is left out."""
    def unreadable(error):                    # (os.walk passes over a folder it can't read)
        if not isinstance(error, (FileNotFoundError, NotADirectoryError)):
            raise error
    for folder, dirs, files in os.walk(os.path.join(root, top), onerror=unreadable, followlinks=True):
        here = os.path.realpath(folder) + os.sep
        dirs[:] = sorted(name for name in dirs if not here.startswith(os.path.realpath(os.path.join(folder, name)) + os.sep))
        yield from (os.path.relpath(os.path.join(folder, name), root).replace(os.sep, '/') for name in sorted(files))


def theirs(old):
    """The player's files in the mod's folder OLD."""
    out = [name for name in names(old) if name == 'settings.json' or name.startswith('settings.json.bad')] + ['dos/RAVITEMS.GFF']
    for top in FOLDERS:
        out += walk(old, top)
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
    """The file AT copied to TO, a new one, down to the disk, with its time but not its rights (a read-only file could
    not be removed on Windows); the digest of what was read."""
    was, held = os.stat(at), hashlib.sha256()
    with open(at, 'rb') as f, open(to, 'xb') as t:
        while part := f.read(1 << 20):
            held.update(part)
            t.write(part)
        t.flush()
        os.fsync(t.fileno())
    with contextlib.suppress(OSError):        # (a drive that keeps no such time)
        os.utime(to, ns=(was.st_atime_ns, was.st_mtime_ns))
    return held.hexdigest()


def digest(at):
    held = hashlib.sha256()
    with open(at, 'rb') as f:
        while part := f.read(1 << 20):
            held.update(part)
    return held.hexdigest()


def same(a, b):
    return is_file(a) and is_file(b) and digest(a) == digest(b)


def being_written(old, rel):
    """Has a program OLD's file REL open to write in it, as far as the system can tell? A save half written looks whole
    otherwise, if its writer pauses. (A network drive may refuse every file so: also the Loader's own, then.)"""
    return refused(path(old, rel)) and not refused(path(old, 'dsloader/__init__.py'))


def refused(at):
    if os.name == 'nt':
        import ctypes
        from ctypes import wintypes
        k32 = ctypes.WinDLL('kernel32', use_last_error=True)
        k32.CreateFileW.restype = wintypes.HANDLE
        k32.CreateFileW.argtypes = (wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE)
        k32.CloseHandle.argtypes = (wintypes.HANDLE,)
        handle = k32.CreateFileW(at, 0x80000000, 1 | 4, None, 3, 0, None)    # (to read, beside others that read)
        if handle == wintypes.HANDLE(-1).value:
            return ctypes.get_last_error() == 32    # (ERROR_SHARING_VIOLATION)
        k32.CloseHandle(handle)
        return False
    import fcntl
    if not hasattr(fcntl, 'F_SETLEASE'):
        return False
    try:
        fd = os.open(at, os.O_RDONLY)
    except FileNotFoundError:
        return False
    try:                                      # (Linux gives no lease to read on a file that is open to be written)
        fcntl.fcntl(fd, fcntl.F_SETSIG, signal.SIGURG)    # (one who opens it just now is told so by a signal: one that does nothing)
        return bool(fcntl.fcntl(fd, fcntl.F_SETLEASE, fcntl.F_RDLCK) or fcntl.fcntl(fd, fcntl.F_SETLEASE, fcntl.F_UNLCK))    # (given back at once)
    except OSError as e:                      # (another's file, or a drive without leases: not known)
        return e.errno == errno.EAGAIN
    finally:
        os.close(fd)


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
    except OSError:
        if os.path.lexists(at):               # (else it never came to be: its folder is none, or the name is too long)
            raise


def own(token, rel, what=''):
    """This copy's own name (TOKEN's) beside the file REL. It has REL's name in it: a folder that can't take that, for
    its letters or its length, is found out before the copy is decided, and a damaged READY can be done without."""
    return f'{rel}.{token}{what}.tmp'


def above(rel):
    """The folders REL is in, the outermost first."""
    parts = rel.split('/')
    return ['/'.join(parts[:n]) for n in range(1, len(parts))]


def read_list(new, name):
    """The copy that the file NAME, PREPARING or READY, is of: 'from' the old folder, 'done' its line for NOTE in hex,
    'token' what tells this copy's own files, 'files' the player's, 'folders' the ones they go in, each with its number
    on the drive. None without one that can be read as such."""
    try:
        with open(os.path.join(new, name), encoding='utf-8') as f:
            last = json.load(f)
        good = (isinstance(last['from'], str) and isinstance(bytes.fromhex(last['done']), bytes) and re.fullmatch('[0-9a-f]{12}', last['token'])
                and isinstance(last['files'], list) and all(map(within, last['files'])) and isinstance(last['folders'], dict))
    except (FileNotFoundError, ValueError, KeyError, TypeError):
        return None
    return last if good else None


def decided(new):
    """The copies that are decided and not done: READY's. Where that is damaged, by the names of their files: those with
    a copy's own name are whole."""
    if not there(os.path.join(new, READY)):
        return []
    last = read_list(new, READY)
    if last:
        return [last]
    for top in FOLDERS:
        if there(path(new, top)):
            os.stat(path(new, top))           # (an error for a link to a drive that is off: its files can't be found now)
    found = {}
    for rel in names(new) + [rel for top in (*FOLDERS, *OWN_MAPS, 'dos') for rel in walk(new, top)]:
        name = re.fullmatch(r'(.+)[.]([0-9a-f]{12})[.]tmp', rel, re.DOTALL)
        if name:
            found.setdefault(name[2], []).append(name[1])
    return [{'from': '', 'done': '', 'token': token, 'files': files, 'folders': {}} for token, files in found.items()]


def clear(new):
    """A copy that stopped before it was decided: its own files removed."""
    last = read_list(new, PREPARING)
    for rel in last['files'] if last else ():
        remove(path(new, own(last['token'], rel, '.part')))
        remove(path(new, own(last['token'], rel)))
    remove(os.path.join(new, PREPARING))


def write_list(new, last):
    with open(os.path.join(new, PREPARING), 'x', encoding='utf-8') as f:
        json.dump(last, f)
        f.flush()
        os.fsync(f.fileno())


def prepare(old, new, line):
    """The player's files in OLD, copied whole beside their places in NEW. READY has its name once all are."""
    rels = theirs(old)
    if os.path.lexists(path(old, PENDING)):   # (after the look: one that comes later makes another list below)
        raise Waits(f"{old} has saves of the player's to put back first ({PENDING})")
    files = [rel for rel in rels if not (rel.startswith(OWN_MAPS) and there(path(new, rel)))]
    folders = sorted({folder for rel in files for folder in above(rel)})
    for folder in folders:
        os.makedirs(path(new, folder), exist_ok=True)
    last = {'from': os.path.abspath(old), 'done': line.hex(), 'token': secrets.token_hex(6), 'files': files,
            'folders': {folder: os.stat(path(new, folder)).st_ino for folder in folders}}
    write_list(new, last)
    held = {}
    for rel in files:
        part = path(new, own(last['token'], rel, '.part'))
        held[rel] = copy(path(old, rel), part)
        put(part, path(new, own(last['token'], rel)))    # (as place does: a drive where that can't be done is found out here)
    for rel, was in held.items():             # (all of them again, now that all are copied: they are of one moment)
        if being_written(old, rel) or digest(path(old, rel)) != was or being_written(old, rel):
            raise Busy(f'{path(old, rel)} is being written')
    if theirs(old) != rels:
        raise Busy(f'{old} changed as it was copied')
    for folder in ['', *folders]:
        flush(path(new, folder))
    patiently(os.rename, os.path.join(new, PREPARING), os.path.join(new, READY))


def place(new, note):
    """The files of a copy that is decided given their names, and its line added to NOTE; how many files."""
    n, wrong = 0, None
    try:
        for last in decided(new):
            line = bytes.fromhex(last['done'])
            if line and line in lines_of(note):    # (it was stopped just before READY went)
                continue
            flush(new)
            for rel in last['files']:
                try:
                    n += place_one(new, last, rel)
                except OSError as e:          # (the others are put in place all the same)
                    wrong = wrong or e
            if wrong:
                raise wrong
            for folder in last['folders']:
                if there(path(new, folder)):
                    flush(path(new, folder))
            if line and not any(is_file(path(last['from'], rel)) and not there(path(new, rel)) for rel in last['files']):
                finish(note, line)            # (else somebody removed one meanwhile: it is copied afresh)
        remove(os.path.join(new, READY))
    except OSError as e:
        raise Unfinished(f'not all in place in {new}: {e}') from e
    return n


def place_one(new, last, rel):
    """The copy LAST's file REL given its name in NEW; whether it was."""
    whole, at = path(new, own(last['token'], rel)), path(new, rel)
    if not there(whole):                      # (it was put in place before the stop, and may be gone since)
        if not there(at):
            for folder in above(rel):         # (or this is not where it was put: a drive that is off)
                if not there(path(new, folder)):
                    break
                if os.stat(path(new, folder)).st_ino != last['folders'].get(folder):
                    raise OSError(errno.ENODEV, 'another folder is in its place', path(new, folder))
        return False
    folder, name = os.path.split(at)
    for n in range(1000):
        to = at if not n else os.path.join(folder, f"Older version{'' if n == 1 else f' {n}'} - {name}")
        try:
            put(whole, to)
            return True
        except FileExistsError:               # (somebody's: it stays)
            if same(whole, to):
                remove(whole)
                return False
    raise FileExistsError(errno.EEXIST, 'no name left', at)


def lock(fd, wait=LOCK_WAIT):
    """FD's file held by this process alone until it is closed, for up to WAIT seconds of another's. On a drive that
    has no locks, nothing."""
    if os.name == 'nt':
        import msvcrt
        def take():
            os.lseek(fd, LOCK_AT, os.SEEK_SET)
            msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
    else:
        import fcntl
        def take():
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    until = time.monotonic() + wait
    while True:
        try:
            return take()
        except OSError as e:
            if e.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                return
            if time.monotonic() >= until:
                raise Busy('another program holds the lock') from e
        time.sleep(0.2)


@contextlib.contextmanager
def not_playing(old):
    """The old one's Loader kept from the game, or Busy if it has it."""
    try:
        f = open(path(old, GAME_LOCK), 'rb')
    except (FileNotFoundError, NotADirectoryError):
        yield
        return
    with f:
        lock(f.fileno(), 0)
        yield


def lines_of(note):
    """The lines of NOTE, the open file. What a stop left of one after them is cut off, or the next would make it whole
    (#417)."""
    note.seek(0)
    text = note.read()
    whole = text[:text.rfind(b'\n') + 1]
    if whole != text:
        note.truncate(len(whole))
    return whole.split(b'\n')[:-1]


def finish(note, line):
    """LINE added to NOTE: whole, or it is as it was."""
    lines_of(note)
    size = note.seek(0, os.SEEK_END)
    try:
        if note.write(line + b'\n') != len(line) + 1:
            raise OSError(errno.ENOSPC, 'no room for the note that the files are copied')
        os.fsync(note.fileno())
    except OSError:
        note.truncate(size)
        raise


def carry_once(old, new, line):
    """What is left of a copy that was decided, then the one from OLD (None for none) unless NOTE has its LINE; how many
    files are put in place."""
    with open(os.path.join(new, NOTE), 'a+b', buffering=0) as note:
        lock(note.fileno())
        n = place(new, note)
        clear(new)
        if old is None or line in lines_of(note):
            return n
        for left in range(TRIES - 1, -1, -1):
            try:
                with not_playing(old):
                    prepare(old, new, line)
                break
            except OSError as e:
                clear(new)
                if not left or not isinstance(e, Busy):
                    raise
            time.sleep(PAUSE)
        n += place(new, note)
        if line not in lines_of(note):
            raise Unfinished(f'files were removed in {new} meanwhile')
        return n


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--to', dest='new', required=True)
    ap.add_argument('--from', dest='old')
    ap.add_argument('--done', type=bytes.fromhex, help='the line for carried-over.txt once all is copied, in hex')
    a = ap.parse_args(argv)
    if (a.old is None) != (a.done is None):
        ap.error('--from and --done go together')
    try:
        if a.old is not None and not os.path.isdir(a.old):
            raise NotCopied(f'{a.old} is gone')
        os.makedirs(a.new, exist_ok=True)
        n = carry_once(a.old, a.new, a.done)
    except OSError as e:
        print(f'not copied: {e}', file=sys.stderr)
        return getattr(e, 'code', 1)
    print(f"{n} files of the player's copied to {a.new}" + (f' from {a.old}' if a.old else ''), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
