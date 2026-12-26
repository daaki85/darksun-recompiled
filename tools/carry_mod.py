#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --from <the old folder> --to <the new folder> --done <hex> [--mod <release>] [--rest]

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).

Nothing is remembered from one run to the next but the lines of NOTE, one for each old folder that is done. Until there
is one, dsun asks again and this begins again, from the old folder's files as they are. What holds at every moment,
wherever this is stopped and whatever other programs write meanwhile:
 A. The old folder is only read.
 B. In the new folder this makes folders and new files, and adds lines to NOTE. It writes over nothing, moves nothing and
    removes nothing, but a file that this very run made and hasn't given its name yet (Own, which knows it by its number
    on the drive and its bytes). One that a stop leaves stays there, as "....tmp": nobody can tell whose it is any more.
 C. A file of the player's gets its name in one step, whole, and only if the name is free. If it is another's, the file is
    kept beside that one (names_for).
    (B and C know a file by what is there just before it is removed or gets its name. No system does both in one step: if
    another program puts a file of its own under that "....tmp", whose name nobody else has, in the moment between, that
    one is removed, or gets the name. By F the player's file is then copied again, beside it.)
 D. No file gets its name before all were found whole on that drive, read again there, each as the old folder had it at
    one moment when nobody was writing it, and before NOTE has the room for its line: a copy that fails for want of room,
    or for a locked folder, leaves nothing of it. (Once names are given, what stops it is the drive's failing, a name that
    can't be given, or the old folder's changing. Those with a name keep it then, and what is new comes beside at the next.)
 E. A folder or a file that can't be reached is not one that isn't there. The old folder's files are looked up anew each
    time, and an error is an error, as is one of the drive's when the files are flushed to it. So is a file or a folder
    that was there at any moment of this run and isn't any more. (One that was gone before, without a link or an empty
    folder in its place, can't be told from one that never was.)
 F. NOTE gets its line only after every file of the old folder was found in the new one, both read again and the same byte
    for byte, with the old one's Loader kept from the game until the line is there. So whatever was lost, changed or cut short on the way is copied again, and at worst there are two of it.
    With --rest, for a drive that is gone for good, the player starts without some: that is never noted as done.

--done is dsun's name for the old folder, as bytes. --mod is for a data folder: the mod that came with the program, put in
the new folder first (start_mod.sync), so that its own maps have their names. The exit codes: 0 done; 1 not copied; 3 not
yet, since a map's test from the area editor was cut short in the old one: the player's own saves wait in its folder, and
its Loader puts them back at its next start (the mod's dsloader/areatest.py); 4 not yet, since a program is writing there,
or plays the old one; 5 not yet, since some of the old one's files can't be reached.
"""
import argparse
import contextlib
import errno
import hashlib
import os
import re
import secrets
import signal
import stat
import sys
import time

from start_mod import OWN_MAPS, digest, files_of, fitted, names_for, path, rename, sync, there

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal', 'area-test-saves')
PENDING = 'area-test-saves/saves.json'        # (the saves an old one is to put back)
ITEMS = 'dos/RAVITEMS.GFF'
COPIED_FROM = 'copied-from.json'              # (in the first two folders: the Loader's list of whose slot each copy is of)
NOTE = 'carried-over.txt'
GAME_LOCK = 'game.lock'                       # (the old Loader's, held while it plays: its launch.GAME_LOCK)
LOCK_AT, LOCK_WAIT = 1 << 20, 60              # (Windows locks bytes: the Loader's own place, far past a file's lines; seconds)
TRIES, PAUSE = 5, 1                           # (for a file that is being written: a save takes a moment)


class Waits(OSError):
    code = 3


class Busy(OSError):
    code = 4


class Unreachable(OSError):
    code = 5


def being_written(at):
    """Has a program the file AT open to write in it, as far as the system can tell? A save half written looks whole
    otherwise, if its writer pauses."""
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
    except OSError as e:                      # (else another's file, or a drive without leases: not known)
        return e.errno == errno.EAGAIN and not shared_drive(fd)
    finally:
        os.close(fd)


def shared_drive(fd):
    """Is FD's file on a Windows share, whose driver gives Linux no lease on any file, written or not?"""
    dev = os.fstat(fd).st_dev
    with contextlib.suppress(OSError), open('/proc/self/mountinfo', encoding='utf-8', errors='replace') as f:
        for line in f:
            if line.split()[2] == f'{os.major(dev)}:{os.minor(dev)}':
                return line.split(' - ')[1].split()[0] in ('cifs', 'smb3')
    return False


class Old:
    """The old folder ROOT. REST: the files that can't be reached are left out (LOST), and the others are looked up."""
    def __init__(self, root, rest=False):
        self.root, self.rest, self.lost, self.met, self.seen, self.places = root, rest, [], set(), set(), []

    def names(self, folder=''):
        """What is in its folder FOLDER, which is there. One with nothing in it that a link leads to, or that is another
        drive's, is where a drive that is off would be, and so is ROOT."""
        try:
            names = sorted(os.listdir(path(self.root, folder)))
        except (FileNotFoundError, NotADirectoryError) as e:
            if folder:
                raise Busy(f'a folder went away meanwhile: {e}') from e    # (looked up again: it may be all that did)
            names = []
        if not names and not folder:
            raise Unreachable(f'{self.root} is gone')
        if not names:
            at = path(self.root, folder)
            if os.path.ismount(at) or os.path.realpath(at) != os.path.join(os.path.realpath(os.path.dirname(at)), os.path.basename(at)):
                self.gone(at, 'nothing is there')
        return names

    def gone(self, at, why):
        if not self.rest:
            raise Unreachable(f"{at} can't be reached: {why}")
        self.lost.append(at)

    def kind(self, rel):
        """What its REL is, a name found there: the kind in os.stat's number, or 0 if it is a link to a drive that is off."""
        at = path(self.root, rel)
        self.seen.add(rel)
        try:
            return stat.S_IFMT(os.stat(at).st_mode)
        except PermissionError:
            raise
        except OSError as e:
            if not there(at):
                raise Busy(f'{at} went away meanwhile') from e
            self.gone(at, e)
            return 0

    def spelled(self, rel):
        """The ways REL is spelled there, its own first: in any case, as in a mod from Windows on a drive that tells them
        apart (#432)."""
        found = ['']
        for part in rel.split('/'):
            found = [folder + name for folder in found for name in sorted(self.names(folder.rstrip('/')), key=lambda name: name != part)
                     if name.lower() == part.lower()]
            if part != rel.split('/')[-1]:
                found = [folder + '/' for folder in found if self.kind(folder) == stat.S_IFDIR]
        return found

    def walk(self, top, chain=()):
        """The files under its folder TOP, as paths from there with forward slashes. A folder may be a link, but one that
        leads back up, or to one it is in already (CHAIN), is left out."""
        here = os.path.realpath(path(self.root, top))
        chain = (*chain, here)
        self.places.append(os.stat(here))
        for name in self.names(top):
            if name.endswith(('.tmp', '.lock')) and not os.path.isdir(path(self.root, f'{top}/{name}')):
                continue
            kind = self.kind(f'{top}/{name}')
            if kind == stat.S_IFREG:
                yield name
            elif kind == stat.S_IFDIR:
                real = os.path.realpath(path(self.root, f'{top}/{name}'))
                if real not in chain and not here.startswith(os.path.join(real, '')):
                    yield from (f'{name}/{rel}' for rel in self.walk(f'{top}/{name}', chain))

    def theirs(self):
        """The player's files there, each with its name in the new one."""
        self.lost, self.places, out = [], [], {}
        if self.spelled(PENDING):
            raise Waits(f"{self.root} has saves of the player's to put back first ({PENDING})")
        settings = sorted((name for name in self.names() if re.match(r'settings\.json($|\.bad)', name, re.I)), key=lambda name: name != name.lower())
        for rel in settings + self.spelled(ITEMS):
            if not rel.endswith(('.tmp', '.lock')) and self.kind(rel) == stat.S_IFREG:
                out[rel] = rel.lower() if rel in settings else ITEMS
        for folder in (*FOLDERS, *OWN_MAPS):
            for top in self.spelled(folder):
                if self.kind(top) == stat.S_IFDIR:
                    out.update({f'{top}/{rel}': f'{folder}/{rel}' for rel in self.walk(top)
                                if folder not in OWN_MAPS or rel.lower().endswith(('.json', '.kept'))})
        return out

    def files(self):
        """The same, each with its digest too; Busy if a program has one open to write, or if anything that this run has met
        there (MET, and SEEN this time) is gone: its folder may be a drive's, and the next look would find no such files."""
        out, self.seen = {}, set()
        try:
            for rel, name in self.theirs().items():
                out[rel] = name, digest(path(self.root, rel)), path(self.root, rel)
                if being_written(path(self.root, rel)):
                    raise Busy(f'{path(self.root, rel)} is being written')
        except (FileNotFoundError, NotADirectoryError) as e:
            raise Busy(f'a file went away meanwhile: {e}') from e
        finally:
            gone = self.met - self.seen
            self.met |= self.seen
        if gone:
            raise Busy(f'went away meanwhile: {", ".join(sorted(gone))}')
        return out


# ---- the new folder
def patiently(do, *args):
    """DO(*ARGS), tried for two seconds on Windows, where a virus scanner holds a file just written for a moment."""
    for left in range(20 if os.name == 'nt' else 0, -1, -1):
        try:
            return do(*args)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.1)


def flush(at):
    """The file AT, or the names in the folder AT, on the disk itself, for a computer that stops. (Windows gives no handle
    for that but to who writes: Own has flushed its files, and the names are Windows' to see to.)"""
    if os.name == 'nt':
        return
    fd = os.open(at, os.O_RDONLY)
    try:
        os.fsync(fd)
    except OSError as e:
        if e.errno not in (errno.EINVAL, errno.ENOTSUP, errno.ENOSYS, errno.EBADF):    # (a drive that has no such thing)
            raise
    finally:
        os.close(fd)


class Own:
    """A file this run makes: the file SOURCE copied to AT, a new one, down to the disk, with its time but not its rights (a
    read-only file could not be removed on Windows)."""
    def __init__(self, source, at):
        self.at, held = at, hashlib.sha256()
        was = os.stat(source)
        with open(source, 'rb') as f, open(at, 'xb', buffering=0) as t:
            self.number = os.fstat(t.fileno())
            try:
                while part := memoryview(f.read(1 << 20)):
                    while part:
                        n = t.write(part)
                        held.update(part[:n])
                        part = part[n:]
                os.fsync(t.fileno())
                bad = None
            except OSError as e:
                bad = e
        self.held = held.hexdigest()
        if bad:
            self.remove()
            raise bad
        with contextlib.suppress(OSError):    # (a drive that keeps no such time)
            os.utime(at, ns=(was.st_atime_ns, was.st_mtime_ns))

    def still(self):
        """Is it the file this run made, with the bytes it wrote?"""
        return there(self.at) and os.path.samestat(os.lstat(self.at), self.number) and patiently(digest, self.at) == self.held

    def remove(self):
        with contextlib.suppress(OSError):    # (then it is left there)
            if self.still():
                patiently(os.remove, self.at)

    def name(self, to):
        """It gets the name TO in the same folder; FileExistsError if there is one of that name, however lately it came."""
        if not self.still():
            raise Busy(f'{self.at} was changed')
        try:
            patiently(rename, self.at, to)
        except OSError as e:
            if os.name == 'nt' or e.errno not in (errno.EINVAL, errno.ENOSYS, errno.ENOTSUP):
                raise
            os.link(self.at, to)              # (a drive that can't: a second name, and the first removed)
            self.remove()


def find(old, new, rel, held, source):
    """The name in NEW of the file SOURCE with the digest HELD that would be REL there, and True; or the first free one for
    it, and False. One that is only a link into the old folder is none: it goes when that does. In the named saves' folders the
    Loader removes its own copy of a slot, "Page 1 slot 01 - ....SAV", for a later one, and its list there tells it which are
    its own: the old one's list never holds in the new one, nor the new one's for the old one's copies. (Where both have
    one folder of saves, by links, it is one list.)"""
    folder, name = rel.rpartition('/')[::2]
    beside = folder in FOLDERS[:2] and (name.lower() == COPIED_FROM or re.match(r'page \d+ slot \d+ - ', name, re.I)
                                        and there(path(new, f'{folder}/{COPIED_FROM}')))
    if beside and there(path(new, rel)) and not in_old(old, new, path(new, rel)) and os.path.samefile(path(new, rel), source):
        return rel, True
    for name in names_for(rel):
        at = path(new, name)
        if not there(at):
            if name == rel and beside:
                continue
            return name, False
        if os.path.isfile(at) and not in_old(old, new, at) and patiently(digest, at) == held:
            return name, True
    raise OSError(errno.EEXIST, 'no name left', path(new, rel))


def in_old(old, new, at):
    """Is AT, a path in NEW, really in OLD, or only to be had through it? (NEW itself may be in a folder of OLD's.)"""
    olds, news = (tuple(os.path.join(p, '') for p in (os.path.abspath(root), os.path.realpath(root))) for root in (old.root, new))
    return any(place.startswith(olds) and not place.startswith(news) for place in ways(at))


def not_there(old, new, folder):
    """An error if FOLDER, a path in NEW to write in, is in OLD, or in a folder that a link in OLD leads to."""
    up = folder
    while not there(up) and up != os.path.dirname(up):
        up = os.path.dirname(up)
    if in_old(old, new, folder) or any(os.path.samestat(os.stat(up), place) for place in old.places):
        raise OSError(errno.EINVAL, 'this folder is the old one', folder)


def ways(at):
    """AT, each path its links lead through, and where it really is."""
    yield os.path.join(os.path.realpath(at), '')
    link = getattr(os.path, 'isjunction', os.path.islink)
    for _ in range(100):                      # (more than any system follows)
        at = top = os.path.abspath(at)
        yield os.path.join(at, '')
        while not os.path.islink(top) and not link(top):
            if os.path.dirname(top) == top:
                return
            top = os.path.dirname(top)
        to = os.readlink(top)
        at = os.path.join(os.path.dirname(top), to[4:] if to.startswith('\\\\?\\') else to, os.path.relpath(at, top))


def carry(old, new):
    """Every file of the player's in OLD put in NEW but those that are there; how many."""
    made, n = {}, 0
    files = old.files()
    try:
        for rel, (name, *_) in files.items():
            if not find(old, new, *files[rel])[1]:
                folder, base = name.rpartition('/')[::2]
                to = path(new, (folder and folder + '/') + fitted('', base, f'.{secrets.token_hex(6)}.tmp'))
                not_there(old, new, os.path.dirname(to))    # (before a folder is made)
                os.makedirs(os.path.dirname(to), exist_ok=True)
                try:
                    made[rel] = Own(path(old.root, rel), to)
                except FileNotFoundError as e:
                    raise Busy(f'a file went away meanwhile: {e}') from e
        if old.files() != files or any(own.held != files[rel][1] or not own.still() for rel, own in made.items()):
            raise Busy(f'{old.root} or a copy changed as it was copied')
        for rel, own in made.items():
            while True:
                name, done = find(old, new, *files[rel])
                if done:
                    break
                with contextlib.suppress(FileExistsError):    # (somebody's, just now: it stays)
                    own.name(path(new, name))
                    n += 1
                    break
        flush_all(new, [find(old, new, *file)[0] for file in files.values()])
        if old.files() != files or not all(find(old, new, *file)[1] for file in files.values()):
            raise Busy(f'{old.root} or {new} changed as it was copied')
        return n
    finally:
        for own in made.values():
            own.remove()


def flush_all(new, names):
    """NEW's files NAMES on the disk, and the names themselves: also those a run before this one put there."""
    folders = {new}
    for name in names:
        with contextlib.suppress(FileNotFoundError):    # (it is missed in a moment)
            flush(path(new, name))
        while name := name.rpartition('/')[0]:
            folders.add(path(new, name))
    for folder in folders:
        flush(folder)


# ---- one at a time, and once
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


@contextlib.contextmanager
def the_note(new):
    """NOTE, open and locked throughout, so a second dsun waits, and finds it done. A link, or a file with a second name, is
    refused: what is written there would be in a file of the player's."""
    at = os.path.join(new, NOTE)
    def plain(got):
        if not stat.S_ISREG(got.st_mode) or got.st_nlink > 1:
            raise OSError(errno.EINVAL, 'not a file of its own', at)
        return got
    if there(at):
        plain(os.lstat(at))
    fd = os.open(at, os.O_RDWR | os.O_CREAT | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_BINARY', 0) | getattr(os, 'O_NOINHERIT', 0), 0o666)
    with os.fdopen(fd, 'r+b', buffering=0) as note:
        lock(fd)
        if not os.path.samestat(plain(os.lstat(at)), plain(os.fstat(fd))):
            raise Busy(f'{at} was changed')
        yield note


def lines_of(note):
    """NOTE's whole lines, and what a stop left of one after them."""
    note.seek(0)
    *lines, rest = note.read().split(b'\n')
    return lines, rest


@contextlib.contextmanager
def room_for(note, line):
    """NOTE with the room for LINE at its end, taken before any file has its name, and where finish() makes it one of its
    lines: until then a zero stands behind it, which no folder's name has (settle_older_mod reads it the same way), as
    behind one that was cut off (#417). If it doesn't come to that the room is given back."""
    end = note.seek(0, os.SEEK_END)
    text = (b'\0\n' if lines_of(note)[1] else b'') + line
    try:
        write(note, end, text + b'\0\n')
        yield end + len(text)
    except BaseException:
        with contextlib.suppress(OSError):
            note.truncate(end)
            os.fsync(note.fileno())
        raise


def finish(note, at):
    write(note, at, b'\n')


def write(note, at, what):
    note.seek(at)
    if note.write(what) != len(what):
        raise OSError(errno.ENOSPC, 'no room for the note that the files are copied')
    os.fsync(note.fileno())


def carry_once(old, new, line, rest=False):
    """The copy from OLD, unless NOTE has its LINE; how many files are put in place. REST: what can be reached of them, and
    then it is no more done than before."""
    old = Old(old, rest)
    with the_note(new) as note:
        if line in lines_of(note)[0]:
            return 0
        for left in range(TRIES - 1, -1, -1):
            try:
                # (until it is noted: a save that its Loader writes after that is one of the old version's)
                with not_playing(old.root), room_for(note, line) as at:
                    n = carry(old, new)
                    if old.lost:
                        raise Unreachable(f"{n} files copied, but not all could be reached: {', '.join(old.lost)}")
                    finish(note, at)
                    return n
            except Busy:
                if not left:
                    raise
            time.sleep(PAUSE)


def say(text):
    with contextlib.suppress(OSError, ValueError):    # (dsun.log on a full disk: the exit code says what was done)
        print(text, file=sys.stderr, flush=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--from', dest='old', required=True)
    ap.add_argument('--to', dest='new', required=True)
    ap.add_argument('--done', type=bytes.fromhex, required=True, help='the line for carried-over.txt once all is copied, in hex')
    ap.add_argument('--mod', help='the mod that came with the program, where the new folder is its copy')
    ap.add_argument('--rest', action='store_true', help="copy what can be reached, though something can't (still 5)")
    a = ap.parse_args(argv)
    try:
        os.makedirs(a.new, exist_ok=True)
        if a.mod:
            for folder in sorted({os.path.dirname(rel) for rel in files_of(a.mod)}):
                not_there(Old(a.old), a.new, path(a.new, folder))
            sync(a.mod, a.new)
        n = carry_once(a.old, a.new, a.done, a.rest)
    except OSError as e:
        say(f'not copied: {e}')
        return getattr(e, 'code', 1)
    say(f"{n} files of the player's copied to {a.new} from {a.old}")
    return 0


if __name__ == '__main__':
    os._exit(main())                          # (Python's own end makes another code of a stderr that fails)
