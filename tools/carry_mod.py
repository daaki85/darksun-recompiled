#!/usr/bin/env python3
"""carry_mod.py: what is the player's in older Obsidian Editions' folders, copied to the one that starts in their place.

    python carry_mod.py --from <an old folder> --done <hex> [--from ... --done ...] --to <the new folder> [--mod <release>] [--rest]

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).

Several old folders are one copy: all of them are done, or none is. Of two different files of one name the first folder's
gets it, which is the one played last (dsun's order). Nothing is remembered from one run to the next but the lines of NOTE, one
for each old folder that is done. Until they are there dsun asks again and this begins again, from the old folders' files as they
are. What holds at every moment, for each old folder, wherever this is stopped and whatever other programs write meanwhile:
 A. The old folder is only read.
 B. In the new folder this makes folders and new files, and adds lines to NOTE. It writes over nothing, moves nothing and
    removes nothing. A file it makes has no name that another program could use before its own (new_file.py), but on the
    drives named there: on those it is called "....tmp" first, this very run removes that name, and one that a stop
    leaves stays, as nobody can tell whose it is any more.
 C. A file of the player's gets its name in one step, whole, and only if the name is free. If it is another's, the file is
    kept beside that one (names_for). (On those drives alone, if another program puts a file of its own under that
    "....tmp" in the instant between a look and the next step, that one may be removed, or get the name. No program can
    rule that out there: new_file.py has why. By F the player's own file is then copied again, beside it.) A name that the
    drive can't have, such as one with a colon on a memory card, becomes one that it can (start_mod.plain).
 D. No file gets its name before all were found whole on that drive, read again there, each as the old folder had it at
    one moment when nobody was writing it, and before NOTE has the room for its line: a copy that fails for want of room,
    or for a locked folder, leaves nothing of it. (Once names are given, what stops it is the drive's failing, a name that
    can't be given, or the old folder's changing. Those with a name keep it then, and what is new comes beside at the next.)
    The copies are all held open until then, so a system that lets a program have fewer files open than there are saves
    (Linux: `ulimit -Hn`, half a million as a rule) has to be told to allow more.
 E. A folder or a file that can't be reached is not one that isn't there. The old folder's files are looked up anew each
    time, and an error is an error, as is one of the drive's when the files are flushed to it. So is a file or a folder
    that was there at any moment of this run and isn't any more. (One that was gone before, without a link or an empty
    folder in its place, can't be told from one that never was.)
 F. NOTE gets its line only after every file of the old folder was found in the new one, both read again and the same byte
    for byte, with the old one's Loader kept from the game until the line is there. (Where that Loader has made no
    game.lock yet there is nothing to keep it by: it is looked for once more just before the line.) The old folder's files are
    looked at once more after the line, and it goes again if one has changed. So whatever was lost,
    changed or cut short on the way is copied again, and at worst there are two of it.
    With --rest, for a drive that is gone for good, the player starts without some: that is never noted as done.

--done is dsun's name for the old folder before it, as bytes. --mod is for a data folder: the mod that came with the program, put in
the new folder first (start_mod.sync), so that its own maps have their names. The exit codes: 0 done; 1 not copied; 3 not
yet, since a map's test from the area editor was cut short in the old one: the player's own saves wait in its folder, and
its Loader puts them back at its next start (the mod's dsloader/areatest.py); 4 not yet, since a program is writing there,
or plays the old one; 5 not yet, since some of the old one's files can't be reached; 6 not copied, since a link in the new
folder leads to the old one. To each but 0, 8 is added for every old folder before the one it is about.
"""
import argparse
import contextlib
import errno
import os
import re
import secrets
import signal
import stat
import sys
import time

from new_file import NewFile, digest, kind, lock, patiently, there, windows
from start_mod import IN_DOS, OWN_MAPS, files_of, fitted, names_for, only_one, path, plain, sync

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal', 'area-test-saves')
PENDING = 'area-test-saves/saves.json'        # (the saves an old one is to put back)
COPIED_FROM = 'copied-from.json'              # (in the first two folders: the Loader's list of whose slot each copy is of)
NOTE = 'carried-over.txt'
GAME_LOCK = 'game.lock'                       # (the old Loader's, held while it plays: its launch.GAME_LOCK)
LOCK_WAIT = 60                                # (seconds)
TRIES, PAUSE = 5, 1                           # (for a file that is being written: a save takes a moment)
NO_SUCH_NAME = (errno.EINVAL, errno.EILSEQ, errno.ENAMETOOLONG)    # (what a drive says to a name it can't have)


class Waits(OSError):
    code = 3


class Busy(OSError):
    code = 4


class Unreachable(OSError):
    code = 5


class Linked(OSError):
    code = 6


@contextlib.contextmanager
def about(number):
    """An error inside is about the old folder with that NUMBER, unless it is known to be about another."""
    try:
        yield
    except OSError as e:
        e.number = getattr(e, 'number', number)
        raise


def elsewhere(at):
    """Is the folder AT another drive's, or a link?"""
    up = os.path.realpath(os.path.dirname(at), strict=True)
    return os.stat(at).st_dev != os.stat(up).st_dev or os.path.realpath(at, strict=True) != os.path.join(up, os.path.basename(at))


def being_written(at):
    """Has a program the file AT open to write in it, as far as the system can tell? A save half written looks whole
    otherwise, if its writer pauses."""
    if os.name == 'nt':
        import ctypes
        k32 = windows()
        handle = k32.CreateFileW(at, 0x80000000, 1 | 4, None, 3, 0, None)    # (to read, beside others that read)
        if handle == ctypes.c_void_p(-1).value:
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
        self.root, self.rest, self.lost, self.met, self.seen, self.places, self.listed = root, rest, [], set(), set(), [], {}

    def names(self, folder=''):
        """What is in its folder FOLDER, which is there. One with nothing in it that a link leads to, or that is another
        drive's, is where a drive that is off would be, and so is ROOT. (Each folder is listed once a look (theirs): between
        two listings one of its names could go away and not be missed.)"""
        if folder in self.listed:
            return self.listed[folder]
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
            if elsewhere(at):
                self.gone(at, 'nothing is there')
        self.listed[folder] = names
        return names

    def gone(self, at, why):
        if not self.rest:
            raise Unreachable(f"{at} can't be reached: {why}")
        self.lost.append(at)

    def kind(self, rel):
        """What its REL is, a name found there: the kind in os.stat's number, or 0 if it is a link to a drive that is off, or
        one of a Loader's own files that come and go (".tmp", ".lock")."""
        at, passing = path(self.root, rel), rel.endswith(('.tmp', '.lock'))
        try:
            found = stat.S_IFMT(os.stat(at).st_mode)
            if passing and found == stat.S_IFREG:
                return 0
            self.seen.add(rel)
            return found
        except PermissionError:
            raise
        except OSError as e:
            if passing and not there(at):
                return 0
            self.seen.add(rel)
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
            found = self.kind(f'{top}/{name}')
            if found == stat.S_IFREG:
                yield name
            elif found == stat.S_IFDIR:
                real = os.path.realpath(path(self.root, f'{top}/{name}'))
                if real not in chain and not here.startswith(os.path.join(real, '')):
                    yield from (f'{name}/{rel}' for rel in self.walk(f'{top}/{name}', chain))

    def theirs(self):
        """The player's files there, each with its name in the new one."""
        self.lost, self.places, self.listed, out = [], [], {}, {}
        if self.spelled(PENDING):
            raise Waits(f"{self.root} has saves of the player's to put back first ({PENDING})")
        settings = sorted((name for name in self.names() if re.match(r'settings\.json($|\.bad)', name, re.I)), key=lambda name: name != name.lower())
        for rel, name in [(rel, rel.lower()) for rel in settings] + [(rel, name) for name in IN_DOS for rel in self.spelled(name)]:
            if self.kind(rel) == stat.S_IFREG:
                out[rel] = name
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


class Done(Old):
    """One that was copied before: nothing of it is."""
    def files(self):
        return {}


# ---- the new folder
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


class Own(NewFile):
    """The file SOURCE copied to a new one, down to the disk, with its time but not its rights (a read-only file could not
    be removed on Windows)."""
    def __init__(self, source, at):
        super().__init__(at)
        try:
            with open(source, 'rb') as f:
                while part := f.read(1 << 20):
                    self.write(part)
                self.flush(os.fstat(f.fileno()))
        except BaseException:
            self.close()
            raise


def find(olds, new, rel, held, source, refused=()):
    """The name in NEW of the file SOURCE with the digest HELD that would be REL there, and True; or the first free one for
    it, and False. One that is only a link into an old folder is none: it goes when that does. In the named saves' folders the
    Loader removes its own copy of a slot, "Page 1 slot 01 - ....SAV", for a later one, and its list there tells it which are
    its own: the old one's list never holds in the new one, nor the new one's for the old one's copies. (Where both have
    one folder of saves, by links, it is one list.) REFUSED: names that the drive can't have (names_for)."""
    if rel in refused:
        rel = plain(rel)
    folder, name = rel.rpartition('/')[::2]
    beside = folder in FOLDERS[:2] and (name.lower() == COPIED_FROM or re.match(r'page \d+ slot \d+ - ', name, re.I)
                                        and there(path(new, f'{folder}/{COPIED_FROM}')))
    if beside and there(path(new, rel)) and not in_old(olds, new, path(new, rel)) and os.path.samefile(path(new, rel), source):
        return rel, True
    for name in names_for(rel):
        at = path(new, name)
        if not there(at):
            if name == rel and beside:
                continue
            return name, False
        if kind(at) == stat.S_IFREG and not in_old(olds, new, at) and patiently(digest, at) == held:
            return name, True
    raise OSError(errno.EEXIST, 'no name left', path(new, rel))


def in_old(olds, new, at):
    """Is AT, a path in NEW, really in one of OLDS, or only to be had through it? (NEW itself may be in a folder of theirs.)"""
    news = roots(new)
    return any(place.startswith(roots(old.root)) and not place.startswith(news) for place in ways(at) for old in olds)


def roots(root):
    return tuple(os.path.join(p, '') for p in (os.path.abspath(root), os.path.realpath(root)))


def not_there(olds, new, folder):
    """An error if FOLDER, a path in NEW to write in, is in one of OLDS, or in a folder that a link in one leads to."""
    up = folder
    while not there(up) and up != os.path.dirname(up):
        up = os.path.dirname(up)
    for number, old in enumerate(olds):
        if in_old([old], new, folder) or any(os.path.samestat(os.stat(up), place) for place in old.places):
            with about(number):
                raise Linked(errno.EINVAL, 'this folder is the old one', folder)


def ways(at):
    """AT, each path its links lead through, and where it really is."""
    yield os.path.join(os.path.realpath(at), '')
    for _ in range(100):                      # (more than any system follows)
        at = top = os.path.abspath(at)
        yield os.path.join(at, '')
        while not is_link(top):
            if os.path.dirname(top) == top:
                return
            top = os.path.dirname(top)
        to = os.readlink(top)
        at = os.path.join(os.path.dirname(top), to[4:] if to.startswith('\\\\?\\') else to, os.path.relpath(at, top))


def is_link(at):
    """Is AT a link, or a junction of Windows'?"""
    try:
        got = os.lstat(at)
    except (FileNotFoundError, NotADirectoryError):
        return False
    return stat.S_ISLNK(got.st_mode) or getattr(got, 'st_reparse_tag', 0) == getattr(stat, 'IO_REPARSE_TAG_MOUNT_POINT', -1)


def copied(olds, new, source, name):
    """SOURCE in a new file, in the folder where NAME is to be."""
    folder, base = name.rpartition('/')[::2]
    to = path(new, (folder and folder + '/') + fitted('', base, f'.{secrets.token_hex(6)}.tmp', 140))
    not_there(olds, new, os.path.dirname(to))     # (before a folder is made)
    os.makedirs(os.path.dirname(to), exist_ok=True)
    try:
        return Own(source, to)
    except FileNotFoundError as e:
        raise Busy(f'a file went away meanwhile: {e}') from e


def carry(olds, new, noted):
    """Every file of the player's in OLDS put in NEW but those that are there; how many. NOTED() once all of them are, and then
    they are looked at once more."""
    made, n, refused = {}, 0, set()
    if os.name != 'nt':                       # (each copy stays open until it has its name)
        import resource
        with contextlib.suppress(OSError, ValueError):
            resource.setrlimit(resource.RLIMIT_NOFILE, (resource.getrlimit(resource.RLIMIT_NOFILE)[1],) * 2)
    def look():
        """{the old folder's number and the file's path there: its name in NEW, its digest and where it is}"""
        found = {}
        for number, old in enumerate(olds):
            with about(number):
                found.update({(number, rel): held for rel, held in old.files().items()})
        return found
    files = look()
    def unchanged():
        now = look()
        for key in files:
            if now.get(key) != files[key]:
                with about(key[0]):
                    raise Busy(f'{files[key][2]} changed as it was copied')
        for number, rel in now.keys() - files.keys():
            with about(number):
                raise Busy(f'{olds[number].root} has got {rel} as it was copied')
    def named(own, name, done):
        """How many files got a name: 1, or none, as somebody has put the same there."""
        if not done:
            own.name(path(new, name))
        return not done
    def refusing(key, do):
        """DO(), and once more with KEY's name REFUSED if the drive says that it can't have it: to a look, a new file or a name."""
        name = files[key][0]
        try:
            with about(key[0]):
                return do()
        except OSError as e:
            if e.errno not in NO_SUCH_NAME or name in refused or plain(name) == name:
                raise
        refused.add(name)
        with about(key[0]):
            return do()
    def place(key):
        return refusing(key, lambda: find(olds, new, *files[key], refused))
    def new_one(key):
        name, _, source = files[key]
        return None if place(key)[1] else copied(olds, new, source, plain(name) if name in refused else name)
    try:
        for key in files:
            if own := refusing(key, lambda: new_one(key)):
                made[key] = own
        unchanged()
        if any(own.wrote.hexdigest() != files[key][1] or not own.whole() for key, own in made.items()):
            raise Busy(f'a copy in {new} changed as it was made')
        for key, own in made.items():
            for left in range(99, -1, -1):
                try:
                    n += refusing(key, lambda: named(own, *place(key)))
                    break
                except FileExistsError as e:  # (somebody's, just now: it stays)
                    if not left:
                        raise Busy(f'a drive that says both that a name is taken and that it is free: {e}') from e
                except FileNotFoundError as e:
                    raise Busy(f'a copy went away meanwhile: {e}') from e
        flush_all(new, [place(key)[0] for key in files])
        if not all(place(key)[1] for key in files):
            raise Busy(f'{new} changed as it was copied to')
        unchanged()                           # (last: what an old one's Loader saves after this is seen when it is noted)
        noted(n)
        unchanged()
        return n
    finally:
        for own in made.values():
            own.close()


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
@contextlib.contextmanager
def not_playing(old):
    """The old one's Loader kept from the game, or Busy if it has it. What is given is called at the end: Busy if there was
    nothing to keep it by, and now there is."""
    at = path(old, GAME_LOCK)
    found = kind(at)
    def still():
        if kind(at) != found:
            raise Busy('the old version has started')
    if found != stat.S_IFREG:
        yield still
        return
    with open(at, 'rb') as f:
        if not lock(f.fileno(), 0, shared=True):
            raise Busy('the old version plays')
        yield still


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
        if not lock(fd, LOCK_WAIT):
            raise Busy('another one copies')
        if not os.path.samestat(plain(os.lstat(at)), plain(os.fstat(fd))):
            raise Busy(f'{at} was changed')
        yield note


def lines_of(note):
    """NOTE's whole lines, and what a stop left of one after them."""
    note.seek(0)
    *lines, rest = note.read().split(b'\n')
    return lines, rest


@contextlib.contextmanager
def room_for(note, new):
    """NOTE with the room for the lines NEW at its end, taken before any file has its name; finish() makes them its lines.
    Until then a zero stands behind each, which no folder's name has (settle_older_mod reads it the same way), as behind one
    that was cut off (#417). If it doesn't come to that, or an error comes after it, the room is given back."""
    end = note.seek(0, os.SEEK_END)
    cut = b'\0\n' if lines_of(note)[1] else b''
    try:
        write(note, end, cut + b''.join(line + b'\0\n' for line in new))
        yield end + len(cut), b''.join(line + b'\n\n' for line in new)
    except BaseException:
        with contextlib.suppress(OSError):
            note.truncate(end)
            os.fsync(note.fileno())
        raise


def finish(note, at, lines):
    write(note, at, lines)                    # (all in one step; an empty line after one says nothing)
    with contextlib.suppress(OSError):
        note.truncate(at + len(lines) - 1)


def write(note, at, what):
    note.seek(at)
    if note.write(what) != len(what):
        raise OSError(errno.ENOSPC, 'no room for the note that the files are copied')
    os.fsync(note.fileno())


def carry_once(folders, new, rest=False):
    """The copy from FOLDERS, {an old one: its line}, but those whose lines NOTE has; how many files are put in place. REST: what
    can be reached of them, and then none is more done than before."""
    with the_note(new) as note:
        done = lines_of(note)[0]
        olds = [None if line in done else Old(folder, rest) for folder, line in folders]
        if not any(olds):
            return 0
        for left in range(TRIES - 1, -1, -1):
            try:
                # (until they are noted: a save that a Loader writes after that is one of the old version's)
                with contextlib.ExitStack() as at_end, room_for(note, [line for old, (_, line) in zip(olds, folders) if old]) as lines:
                    stills = []
                    for number, old in enumerate(olds):
                        with about(number):
                            stills.append(old and at_end.enter_context(not_playing(old.root)))
                    def noted(n):
                        for number, old in enumerate(olds):
                            with about(number):
                                if old and old.lost:
                                    raise Unreachable(f"{n} files copied, but not all could be reached: {', '.join(old.lost)}")
                                if old:
                                    stills[number]()
                        finish(note, *lines)
                    return carry([old or Done(folder) for old, (folder, _) in zip(olds, folders)], new, noted)
            except Busy:
                if not left:
                    raise
            time.sleep(PAUSE)


def say(text):
    with contextlib.suppress(OSError, ValueError):    # (dsun.log on a full disk: the exit code says what was done)
        print(text, file=sys.stderr, flush=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from older Obsidian Editions' folders.")
    ap.add_argument('--from', dest='olds', action='append', required=True, help='an old folder, the one played last first')
    ap.add_argument('--to', dest='new', required=True)
    ap.add_argument('--done', dest='lines', action='append', type=bytes.fromhex, required=True,
                    help="the old folder's line for carried-over.txt once all is copied, in hex")
    ap.add_argument('--mod', help='the mod that came with the program, where the new folder is its copy')
    ap.add_argument('--rest', action='store_true', help="copy what can be reached, though something can't (still 5)")
    a = ap.parse_args(argv)
    if len(a.olds) != len(a.lines):
        ap.error('each --from needs its --done')
    try:
        os.makedirs(a.new, exist_ok=True)
        if a.mod:
            for folder in sorted({os.path.dirname(rel) for rel in files_of(a.mod)}):
                not_there([Old(old) for old in a.olds], a.new, path(a.new, folder))
            with only_one(a.new):
                sync(a.mod, a.new)
        n = carry_once(list(zip(a.olds, a.lines)), a.new, a.rest)
    except OSError as e:
        say(f'not copied: {e}')
        return getattr(e, 'code', 1) + 8 * getattr(e, 'number', 0)
    say(f"{n} files of the player's copied to {a.new} from {', '.join(a.olds)}")
    return 0


if __name__ == '__main__':
    os._exit(main())                          # (Python's own end makes another code of a stderr that fails)
