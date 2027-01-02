#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --from <the old folder> --done <hex> [--done <hex> ...] --to <the new folder> [--mod <release>] [--again | --fresh] [--rest]

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).

One old folder is copied. If there are several, the player has said which one is theirs: no date or version could tell.
Nothing is remembered from one run to the next but the lines of NOTE, one for the old folder that is done, and one for each
other that the player didn't pick, so that they aren't asked about it at every start. Until the first is there dsun asks again
and this begins again, from the old folder's files as they are. What holds at every moment, wherever this is stopped and whatever other
programs write meanwhile:
 A. The old folder is only read.
 B. In the new folder this makes folders and new files, and adds lines to NOTE. It writes over nothing, moves nothing and
    removes nothing. (A NOTE with a second name, such as a backup's by hard links, is made anew under its own first, so that
    the other stays as it is.) A file it makes has no name that another program could use before its own (new_file.py), but on the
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
    looked at once more after the line, and it goes again if one has changed: read whole, and then their names, sizes and dates
    alone, which takes no time. So whatever was lost, changed or cut short on the way is copied again, and at worst there are
    two of it. (What the old one does after that is a play of the old one, and stays there.)
    With --rest, for a drive that is gone for good or a folder that can't be read, the player starts without some, or without
    all of it: that is never noted as done.

--done is dsun's name for the old folder, as bytes; those after the first are the others'. --again copies one that NOTE has: the
player went back to it, and what they played there since comes too. --fresh copies nothing: the player
wants none of it, and NOTE gets all the lines. --mod is for a data folder: the mod that came with the program, put in
the new folder first (start_mod.sync), so that its own maps have their names. The exit codes: 0 done; 1 not copied; 3 not
yet, since a map's test from the area editor was cut short in the old one: the player's own saves wait in its folder, and
its Loader puts them back at its next start (the mod's dsloader/areatest.py); 4 not yet, since a program is writing there,
or plays the old one; 5 not yet, since some of the old one's files can't be reached; 6 not copied, since a link in the new
folder leads to the old one.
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
JOURNAL, READING = 'Journal/journal.jsonl', 'Journal/quests.json'    # (the second, the quests' last reading, is of a line of the first)
SETTINGS = re.compile(r'(older version( \d+)? - )*settings\.json($|\.bad)', re.I)    # (the first part: put beside another's by a copy before (names_for))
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


def missing(at):
    """Is nothing called AT? No, if that can't be told."""
    try:
        return not there(at)
    except OSError:
        return False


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
        self.no_lock, self.stamps = [], {}    # (LOST from the start: its game.lock, if it can't be read; and see same)

    def names(self, folder=''):
        """What is in its folder FOLDER, which is there. One with nothing in it that a link leads to, or that is another
        drive's, is where a drive that is off would be, and so is ROOT. (Each folder is listed once a look (theirs): between
        two listings one of its names could go away and not be missed.)"""
        if folder in self.listed:
            return self.listed[folder]
        at = path(self.root, folder)
        self.listed[folder] = []
        try:
            names = sorted(os.listdir(at))
            empty = not names and (not folder or elsewhere(at))
        except (FileNotFoundError, NotADirectoryError) as e:
            if folder:
                raise Busy(f'a folder went away meanwhile: {e}') from e    # (looked up again: it may be all that did)
            names, empty = [], True
        except OSError as e:
            self.gone(at, e)
            return []
        if empty:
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
        except OSError as e:
            if passing and missing(at):
                return 0
            self.seen.add(rel)
            if missing(at):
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
        try:
            self.places.append(os.stat(here))
        except FileNotFoundError:
            raise
        except OSError as e:
            return self.gone(path(self.root, top), e)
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
        self.lost, self.places, self.listed, out = [*self.no_lock], [], {}, {}
        if self.spelled(PENDING):
            raise Waits(f"{self.root} has saves of the player's to put back first ({PENDING})")
        settings = sorted((name for name in self.names() if SETTINGS.match(name)), key=lambda name: name != name.lower())
        for rel, name in [(rel, rel.lower().replace('older', 'Older')) for rel in settings] + [(rel, name) for name in IN_DOS for rel in self.spelled(name)]:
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
        out, self.seen, self.stamps = {}, set(), {}
        try:
            for rel, name in self.theirs().items():
                at = path(self.root, rel)
                try:
                    self.stamps[rel] = stamp(at)
                    out[rel] = name, digest(at), at
                    if being_written(at):
                        raise Busy(f'{at} is being written')
                except (Busy, FileNotFoundError, NotADirectoryError):
                    raise
                except OSError as e:
                    if os.name == 'nt' and being_written(at):    # (or held by one that shares it with nobody)
                        raise Busy(f'{at} is held by another program') from e
                    out.pop(rel, None)
                    self.gone(at, e)
        except (FileNotFoundError, NotADirectoryError) as e:
            raise Busy(f'a file went away meanwhile: {e}') from e
        finally:
            gone = self.met - self.seen
            self.met |= self.seen
        gone = [rel for rel in gone if not path(self.root, rel).startswith(tuple(os.path.join(at, '') for at in self.lost))]
        if gone:                              # (but what is behind one of the LOST is known to be)
            raise Busy(f'went away meanwhile: {", ".join(sorted(gone))}')
        return out

    def same(self):
        """Has every file still the size and the dates that it had as files() read it, and is there no other?"""
        try:
            return {rel: stamp(path(self.root, rel)) for rel in self.theirs()} == self.stamps
        except (Busy, FileNotFoundError, NotADirectoryError):
            return False


def stamp(at):
    got = os.stat(at)
    return got.st_size, got.st_mtime_ns, got.st_ino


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


def parts(source, was):
    """The bytes of the old folder's file SOURCE, and its os.stat added to WAS. One that can't be read is Busy: the next look tells why (Old.gone)."""
    try:
        with open(source, 'rb') as f:
            while part := f.read(1 << 20):
                yield part
            was.append(os.fstat(f.fileno()))
    except OSError as e:
        raise Busy(f"{source} can't be read: {e}") from e


class Own(NewFile):
    """The file SOURCE copied to a new one, down to the disk, with its time but not its rights (a read-only file could not
    be removed on Windows)."""
    def __init__(self, source, at):
        super().__init__(at)
        try:
            was = []
            for part in parts(source, was):
                self.write(part)
            self.flush(*was)
        except BaseException:
            self.close()
            raise


def find(old, new, rel, held, source, refused=(), apart=False):
    """The name in NEW of the file SOURCE with the digest HELD that would be REL there, and True; or the first free one for
    it, and False. One that is only a link into the old folder is none: it goes when that does. In the named saves' folders the
    Loader removes its own copy of a slot, "Page 1 slot 01 - ....SAV", for a later one, and its list there tells it which are
    its own: the old one's list never holds in the new one, nor the new one's for the old one's copies. (Where both have
    one folder of saves, by links, it is one list.) REFUSED: names that the drive can't have (names_for). APART: it isn't to have
    REL itself, unless it has it."""
    if rel in refused:
        rel = plain(rel)
    folder, name = rel.rpartition('/')[::2]
    beside = folder in FOLDERS[:2] and (name.lower() == COPIED_FROM or re.match(r'page \d+ slot \d+ - ', name, re.I)
                                        and there(path(new, f'{folder}/{COPIED_FROM}')))
    beside = beside or apart
    if beside and there(path(new, rel)) and not in_old(old, new, path(new, rel)) and os.path.samefile(path(new, rel), source):
        return rel, True
    for name in names_for(rel):
        at = path(new, name)
        if not there(at):
            if name == rel and beside:
                continue
            return name, False
        if kind(at) == stat.S_IFREG and not in_old(old, new, at) and patiently(digest, at) == held:
            return name, True
    raise OSError(errno.EEXIST, 'no name left', path(new, rel))


def in_old(old, new, at):
    """Is AT, a path in NEW, really in OLD, or only to be had through it? (NEW itself may be in a folder of its.)"""
    news = roots(new)
    return any(place.startswith(roots(old.root)) and not place.startswith(news) for place in ways(at))


def roots(root):
    return tuple(os.path.join(p, '') for p in (os.path.abspath(root), os.path.realpath(root)))


def not_there(old, new, folder):
    """An error if FOLDER, a path in NEW to write in, is in OLD, or in a folder that a link in it leads to."""
    up = folder
    while not there(up) and up != os.path.dirname(up):
        up = os.path.dirname(up)
    if in_old(old, new, folder) or any(os.path.samestat(os.stat(up), place) for place in old.places):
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


def copied(old, new, source, name):
    """SOURCE in a new file, in the folder where NAME is to be."""
    folder, base = name.rpartition('/')[::2]
    to = path(new, (folder and folder + '/') + fitted('', base, f'.{secrets.token_hex(6)}.tmp', 140))
    not_there(old, new, os.path.dirname(to))     # (before a folder is made)
    os.makedirs(os.path.dirname(to), exist_ok=True)
    try:
        return Own(source, to)
    except FileNotFoundError as e:
        raise Busy(f'a file went away meanwhile: {e}') from e


def carry(old, new, noted):
    """Every file of the player's in OLD put in NEW but those that are there; how many. NOTED() once all of them are, and then
    they are looked at once more."""
    made, n, refused = {}, 0, set()
    if os.name != 'nt':                       # (each copy stays open until it has its name)
        import resource
        with contextlib.suppress(OSError, ValueError):
            resource.setrlimit(resource.RLIMIT_NOFILE, (resource.getrlimit(resource.RLIMIT_NOFILE)[1],) * 2)
    files = old.files()                       # ({its path there: its name in NEW, its digest and where it is})
    def unchanged():
        now = old.files()
        for rel in files:
            if now.get(rel) != files[rel]:
                raise Busy(f'{files[rel][2]} changed as it was copied')
        if more := now.keys() - files.keys():
            raise Busy(f'{old.root} has got {", ".join(sorted(more))} as it was copied')
    def named(own, name, done):
        """How many files got a name: 1, or none, as somebody has put the same there."""
        if not done:
            own.name(path(new, name))
        return not done
    def refusing(rel, do):
        """DO(), and once more with REL's name REFUSED if the drive says that it can't have it: to a look, a new file or a name."""
        name = files[rel][0]
        try:
            return do()
        except OSError as e:
            if e.errno not in NO_SUCH_NAME or name in refused or plain(name) == name:
                raise
        refused.add(name)
        return do()
    def place(rel):
        return refusing(rel, lambda: find(old, new, *files[rel], refused, apart(rel)))
    def apart(rel):
        """Is it the quests' reading of a Journal that isn't the one in use in NEW?"""
        at = path(new, JOURNAL)
        if files[rel][0].lower() != READING.lower() or kind(at) != stat.S_IFREG:
            return False
        return digest(at) not in [held for name, held, _ in files.values() if name.lower() == JOURNAL.lower()]
    def new_one(rel):
        name, _, source = files[rel]
        return None if place(rel)[1] else copied(old, new, source, plain(name) if name in refused else name)
    try:
        for rel in files:
            if own := refusing(rel, lambda: new_one(rel)):
                made[rel] = own
        unchanged()
        if any(own.wrote.hexdigest() != files[rel][1] or not own.whole() for rel, own in made.items()):
            raise Busy(f'a copy in {new} changed as it was made')
        for rel, own in made.items():
            for left in range(99, -1, -1):
                try:
                    n += refusing(rel, lambda: named(own, *place(rel)))
                    break
                except FileExistsError as e:  # (somebody's, just now: it stays)
                    if not left:
                        raise Busy(f'a drive that says both that a name is taken and that it is free: {e}') from e
                except FileNotFoundError as e:
                    raise Busy(f'a copy went away meanwhile: {e}') from e
        flush_all(new, [place(rel)[0] for rel in files])
        if not all(place(rel)[1] for rel in files):
            raise Busy(f'{new} changed as it was copied to')
        unchanged()                           # (last: what an old one's Loader saves after this is seen when it is noted)
        noted(n)
        unchanged()
        if not old.same():
            raise Busy(f'{old.root} changed as it was looked at')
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
    """The Loader of OLD kept from the game, or Busy if it has it. What is given is called at the end: Busy if there was
    nothing to keep it by, and now there is."""
    at, f = path(old.root, GAME_LOCK), None
    def still():
        try:
            now = kind(at)
        except OSError as e:
            raise Busy(f"{at} can't be looked at: {e}") from e
        if now != found:
            raise Busy('the old version has started')
    try:
        found = kind(at)
        if found == stat.S_IFREG:
            f = open(at, 'rb')
    except FileNotFoundError as e:
        raise Busy(f'the old version has just ended: {e}') from e
    except OSError as e:
        old.gone(at, e)
        old.no_lock = [at]
    if not f:
        yield (lambda: None) if old.no_lock else still
        return
    with f:
        if not lock(f.fileno(), 0, shared=True):
            raise Busy('the old version plays')
        yield still


@contextlib.contextmanager
def the_note(new):
    """NOTE, open and locked throughout, so a second dsun waits, and finds it done. A link is refused, and a file with a second
    name made anew: what is written there would be in a file of the player's."""
    at = os.path.join(new, NOTE)
    def plain(got):
        if not stat.S_ISREG(got.st_mode) or got.st_nlink > 1:
            raise OSError(errno.EINVAL, 'not a file of its own', at)
        return got
    if there(at):
        got = os.lstat(at)
        if stat.S_ISREG(got.st_mode) and got.st_nlink > 1:
            anew(at)
        plain(os.lstat(at))
    fd = os.open(at, os.O_RDWR | os.O_CREAT | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_BINARY', 0) | getattr(os, 'O_NOINHERIT', 0), 0o666)
    with os.fdopen(fd, 'r+b', buffering=0) as note:
        if not lock(fd, LOCK_WAIT):
            raise Busy('another one copies')
        if not os.path.samestat(plain(os.lstat(at)), plain(os.fstat(fd))):
            raise Busy(f'{at} was changed')
        yield note


def anew(at):
    """The file AT made again, with its bytes: any other name that it had is the old file's alone."""
    with open(at, 'rb') as f:
        held = f.read()
    new = NewFile(f'{at}.{secrets.token_hex(6)}.new')
    try:
        new.write(held)
        new.flush()
        new.name(at, over=True)
    finally:
        new.close()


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
    if not lines:                             # (NOTE has them all: one copied --again)
        return
    write(note, at, lines)                    # (all in one step; an empty line after one says nothing)
    with contextlib.suppress(OSError):
        note.truncate(at + len(lines) - 1)


def write(note, at, what):
    note.seek(at)
    if note.write(what) != len(what):
        raise OSError(errno.ENOSPC, 'no room for the note that the files are copied')
    os.fsync(note.fileno())


def carry_once(folder, new, own, others=(), rest=False, again=False):
    """The copy from FOLDER, the old one, unless NOTE has OWN, its line; how many files are put in place. OTHERS: the lines of those
    the player didn't pick. REST: what can be reached of it, and then it is no more done than before. AGAIN: though NOTE has OWN."""
    with the_note(new) as note:
        done = lines_of(note)[0]
        if own in done and not again:
            return 0
        old = Old(folder, rest)
        for left in range(TRIES - 1, -1, -1):
            try:
                # (until it is noted: a save that its Loader writes after that is one of the old version's)
                with not_playing(old) as still, room_for(note, [line for line in (own, *others) if line not in done]) as lines:
                    def noted(n):
                        if old.lost:
                            raise Unreachable(f"{n} files copied, but not all could be reached: {', '.join(old.lost)}")
                        still()
                        finish(note, *lines)
                    return carry(old, new, noted)
            except Busy:
                if not left:
                    raise
            time.sleep(PAUSE)


def note_only(new, wanted):
    """NOTE in the folder NEW with the lines WANTED, and nothing copied."""
    with the_note(new) as note:
        done = lines_of(note)[0]
        with room_for(note, [line for line in wanted if line not in done]) as lines:
            finish(note, *lines)


def say(text):
    with contextlib.suppress(OSError, ValueError):    # (dsun.log on a full disk: the exit code says what was done)
        print(text, file=sys.stderr, flush=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--from', dest='old', required=True, help='the old folder')
    ap.add_argument('--to', dest='new', required=True)
    ap.add_argument('--done', dest='lines', action='append', type=bytes.fromhex, required=True,
                    help="the old folder's line for carried-over.txt once all is copied, in hex, and then the others' that weren't picked")
    ap.add_argument('--mod', help='the mod that came with the program, where the new folder is its copy')
    ap.add_argument('--again', action='store_true', help='copy it though it is noted: it was played since')
    ap.add_argument('--fresh', action='store_true', help='copy nothing, and note them all')
    ap.add_argument('--rest', action='store_true', help="copy what can be reached, though something can't (still 5)")
    a = ap.parse_args(argv)
    try:
        os.makedirs(a.new, exist_ok=True)
        if a.fresh:
            note_only(a.new, a.lines)
            say(f'nothing copied to {a.new}, as the player asked')
            return 0
        if a.mod:
            for folder in sorted({os.path.dirname(rel) for rel in files_of(a.mod)}):
                not_there(Old(a.old), a.new, path(a.new, folder))
            with only_one(a.new):
                sync(a.mod, a.new)
        n = carry_once(a.old, a.new, a.lines[0], a.lines[1:], a.rest, a.again)
    except OSError as e:
        say(f'not copied: {e}')
        return getattr(e, 'code', 1)
    say(f"{n} files of the player's copied to {a.new} from {a.old}")
    return 0


if __name__ == '__main__':
    os._exit(main())                          # (Python's own end makes another code of a stderr that fails)
