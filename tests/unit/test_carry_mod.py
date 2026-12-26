"""The player's files carried from an older Obsidian Edition: the rules A to F at the top of tools/carry_mod.py, held
with the copy stopped, or met by another program, at every line it runs."""
import contextlib
import gc
import errno
import io
import itertools
import linecache
import opcode
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import carry_mod  # noqa: E402
import new_file  # noqa: E402

SAVE = 'Named saves/one.sav'
MINE = {'settings.json': '{"mine": 1}', SAVE: 'original game', 'Named saves (Wake of the Ravager)/b/two.sav': 'two ' * 9}
LATER = {**MINE, 'settings.json': '{"mine": 2}', SAVE: 'played on'}
OLDER = 'Named saves/Older version - one.sav'
STOP = '--stop'                                 # (this file as a program: a copy to end, where there is no fork)
OWN = re.compile(r'.+\.[0-9a-f]{12}\.tmp|carried-over\.txt(\.[0-9a-f]{12}\.new)?')
MEMORY = '/dev/shm' if os.path.isdir('/dev/shm') else None    # (hundreds of copies, each flushed to the disk: a drive that is quick)
carry_mod.TRIES, carry_mod.PAUSE = 2, 0.001
RETURN = opcode.opmap['RETURN_VALUE'] if sys.version_info[:2] == (3, 12) else None
STEP = 1 if hasattr(os, 'fork') else 7         # (Windows: a new Python for each stop takes long, so every seventh line)


class At:
    """Runs DO just before the line numbered N of the copy's code, counted as they run."""
    def __init__(self, n, do):
        self.n, self.do, self.lines = n, do, 0

    def __call__(self, frame, event, arg):
        if frame.f_code.co_filename not in (carry_mod.__file__, new_file.__file__):
            return None
        # (Python 3.12 tells of a line `return a and b` a second time, once b has been asked: no moment before a line)
        if event == 'line' and (RETURN is None or frame.f_code.co_code[frame.f_lasti] != RETURN):
            self.lines += 1
            if self.n and self.lines >= self.n:
                self.line = linecache.getline(frame.f_code.co_filename, frame.f_lineno)
                self.act()
        return self

    def act(self):
        try:
            self.do()
            self.n = 0
        except PermissionError:               # (Windows: the copy has that file open; a line later, then)
            pass

    def __enter__(self):
        sys.settrace(self)
        return self

    def __exit__(self, *a):
        sys.settrace(None)
        if 0 < self.n <= self.lines:
            self.act()


class Watch:
    """Rules A and B, by the system calls themselves (Python's audit events): what the copy does to a file that is not
    its own, while it is at work."""
    CALLS = {'open', 'os.remove', 'os.rename', 'os.link', 'os.rmdir', 'os.mkdir', 'os.truncate', 'shutil.rmtree', 'shutil.move'}
    roots = None

    @classmethod
    def event(cls, name, args):
        if not cls.roots or name not in cls.CALLS or '__pycache__' in str(args[0]):
            return
        f = sys._getframe(1)
        while f and f.f_code.co_filename not in (__file__, carry_mod.__file__):
            f = f.f_back
        if not f or f.f_code.co_filename == __file__:    # (the other program's doing)
            return
        def ours(at):
            at = os.path.abspath(os.fsdecode(at))
            if name == 'os.link' and at.startswith('/proc/self/fd/') or name == 'open' and args[2] & getattr(os, 'O_TMPFILE', 0) == getattr(os, 'O_TMPFILE', -1):
                return True                   # (one that has no name yet)
            return at.startswith(str(cls.roots[1]) + os.sep) and OWN.fullmatch(os.path.basename(at))
        if name == 'open' and isinstance(args[0], (str, bytes)) and args[2] & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND):
            cls.wrong += [] if ours(args[0]) else [(name, args)]
        elif name == 'os.mkdir':
            cls.wrong += [] if (str(args[0]) + os.sep).startswith(str(cls.roots[1]) + os.sep) else [(name, args)]
        elif name != 'open':                  # (what a rename or a link makes is put()'s, never over another)
            cls.wrong += [] if ours(args[0]) else [(name, args)]


sys.addaudithook(Watch.event)
real_rename, real_nameless, real_second = new_file.rename, new_file.nameless, new_file.second_name


def renamed(at, to):                          # (on Linux by a call of the system's that Python tells nobody of)
    sys.audit('os.rename', at, to, -1, -1)
    real_rename(at, to)


new_file.rename = renamed


def cannot(*a):
    raise OSError(errno.EPERM, 'not here')


def put(root, files):
    for name, text in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text)


def replace(root, files):
    """FILES written as a careful program does: whole, then in one step."""
    for name, text in files.items():
        put(root, {name + '.other.tmp': text})
        os.replace(root / (name + '.other.tmp'), root / name)


def lead(at, to):
    """The folder AT made a link to the folder TO, there or not. (On Windows a junction, which anybody may make.)"""
    if os.name == 'nt':
        subprocess.run(['cmd', '/c', 'mklink', '/J', str(at), str(to)], check=True, stdout=subprocess.DEVNULL)
    else:
        Path(at).symlink_to(to)


class CarryMod(unittest.TestCase):
    def setUp(self):
        self.old, self.new = self.folders()

    def folders(self, saves_in=None):
        """The two mods' folders, the new one's Named saves in the folder SAVES_IN of another drive if given."""
        tmp = tempfile.mkdtemp(dir=MEMORY)
        self.addCleanup(shutil.rmtree, tmp, ignore_errors=os.name == 'nt')    # (a stop played in this process can leave a file open there)
        old, new = Path(tmp).resolve() / 'old', Path(tmp).resolve() / 'new'
        put(old, MINE)
        new.mkdir()
        if saves_in:
            there = tempfile.TemporaryDirectory(dir=saves_in)
            self.addCleanup(there.cleanup)
            lead(new / 'Named saves', there.name)
        return old, new

    def carry(self, old, new, at=None, *more):
        """One run; its exit code."""
        Watch.roots, Watch.wrong = [old, new], []
        try:
            with contextlib.redirect_stderr(io.StringIO()), at or contextlib.nullcontext():
                return carry_mod.main(['--from', str(old), '--to', str(new), '--done', os.fsencode(old).hex(), *more])
        finally:
            Watch.roots = None
            self.assertEqual(Watch.wrong, [])

    def files(self, new, all=False):
        """What NEW has but the copy's note, and but the copy's own that a stop left, unless ALL."""
        return self.every_file(new, lambda name: all or not re.fullmatch(r'.+\.[0-9a-f]{12}\.tmp', name))

    def every_file(self, new, wanted=lambda name: True):
        return {os.path.relpath(os.path.join(folder, name), new).replace(os.sep, '/'): Path(folder, name).read_text()
                for folder, _, names in os.walk(new, followlinks=True) for name in names
                if name != carry_mod.NOTE and wanted(name) and Path(folder, name).exists()}

    def noted(self, old, new):
        return os.fsencode(old) in (new / carry_mod.NOTE).read_bytes().split(b'\n')[:-1] if (new / carry_mod.NOTE).exists() else False

    def lines(self, more={}):
        """How many lines a copy runs, with MORE in the old folder."""
        at = At(0, None)
        old, new = self.folders()
        put(old, more)
        self.assertEqual(self.carry(old, new, at), 0)
        self.assertGreater(at.lines, 50)
        return at.lines

    def stopped(self, old, new, n):
        """The copy in a process of its own, ended there and then at its N-th line; False if it had fewer."""
        if not hasattr(os, 'fork'):
            return subprocess.run([sys.executable, __file__, STOP, old, new, str(n)]).returncode == 9
        pid = os.fork()
        if not pid:
            try:
                self.stop(old, new, n)
            finally:
                os._exit(0)
        return os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]) == 9

    def stop(self, old, new, n):
        self.carry(old, new, At(n, lambda: os._exit(9)))

    def every_stop(self, drive=None):
        for n in range(1, 100000, STEP):
            old, new = self.folders(drive)
            if not self.stopped(old, new, n):
                self.assertGreater(n, 50)
                return
            self.assertLessEqual(self.files(new).items(), MINE.items(), n)    # (whole, or not there)
            if self.noted(old, new):
                self.assertEqual(self.files(new), MINE, n)
            yield n, old, new

    @contextlib.contextmanager
    def patched(self, where, name, make):
        """WHERE's NAME is MAKE(the real one) meanwhile."""
        real = getattr(where, name)
        setattr(where, name, make(real))
        try:
            yield
        finally:
            setattr(where, name, real)

    @contextlib.contextmanager
    def on_a_drive(self, links=True, renames=True):
        """On Linux one that has no nameless files (a network's), or no second names either (FAT), nor a rename that is never
        over another."""
        new_file.nameless = lambda folder: None
        new_file.second_name = real_second if links else cannot
        new_file.rename = renamed if renames else cannot
        try:
            yield
        finally:
            new_file.nameless, new_file.second_name, new_file.rename = real_nameless, real_second, renamed

    def every_drive(self):
        return [contextlib.nullcontext(), *(self.on_a_drive(*a) for a in ((), (False,), (False, False)) if os.name != 'nt')]

    # ---- another program writes in the new folder
    def test_a_save_written_there_meanwhile_stays(self):
        """#409, at every line; its bytes the same as the copy's, or not."""
        for text, drive in (('played here', self.every_drive()[0]), (MINE[SAVE], self.every_drive()[-1])):
            drive.__enter__()
            self.addCleanup(drive.__exit__, None, None, None)
            for n in range(1, self.lines() + 1, STEP):
                old, new = self.folders()
                before = []
                def write():
                    before.append(self.noted(old, new) or (new / SAVE).exists())
                    replace(new, {SAVE: text})
                self.assertEqual(self.carry(old, new, At(n, write)), 0, n)
                got = self.files(new, all=True)
                if before[0] and OLDER not in got:                       # (it went over the copy's own, already in its place)
                    got[OLDER] = MINE[SAVE]
                self.assertEqual(got, {**MINE, SAVE: text, **({} if text == MINE[SAVE] and OLDER not in got else {OLDER: MINE[SAVE]})}, n)

    def test_a_save_written_there_after_a_stop_stays(self):
        """#414, #425: also one with the very bytes the copy had for it, and the old one played on since."""
        for n, old, new in self.every_stop():
            noted, was = self.noted(old, new), self.files(new)
            text = 'played here' if n % 2 else MINE[SAVE]
            replace(new, {SAVE: text})
            replace(old, LATER)
            self.assertEqual(self.carry(old, new), 0)
            got = self.files(new)
            self.assertEqual(got[SAVE], text, n)
            if not noted:
                self.all_there(LATER, got, n)
            self.assertLessEqual({k: v for k, v in was.items() if k != SAVE}.items(), got.items(), n)

    def all_there(self, files, got, n=None):
        """Every one of FILES is in GOT, under its name or beside it."""
        for name, text in files.items():
            self.assertIn(text, [got.get(at) for at in itertools.islice(carry_mod.names_for(name), 5)], (n, name))

    def test_two_saves_written_there_one_after_the_other(self):
        """#415: the first is moved away by its own program, and another written under the name."""
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            def write():
                replace(new, {SAVE: 'save A'})
                os.rename(new / SAVE, new / 'Named saves/moved.sav')
                replace(new, {SAVE: 'save B'})
            self.assertEqual(self.carry(old, new, At(n, write)), 0, n)
            got = self.files(new)
            self.assertEqual((got[SAVE], got['Named saves/moved.sav']), ('save B', 'save A'), n)

    def test_what_happens_to_its_own_files_after_a_stop(self):
        """#425, #426: taken away or cut short by a cleaning program, or the disk. They count for nothing. On Linux's own drives
        there are none, and on Windows only of a stop between two calls (new_file.held_alone, named)."""
        left = [n for n, _, new in self.every_stop() if list(new.rglob('*.tmp'))]
        self.assertLess(len(left), 30 if os.name == 'nt' else 1, left)
        if os.name != 'nt':
            with self.on_a_drive():
                self.what_happens_to_its_own_files_after_a_stop()

    def what_happens_to_its_own_files_after_a_stop(self):
        for n, old, new in self.every_stop():
            left, cut = list(new.rglob('*.tmp')), n % 2
            for at in left:                                              # (one more name of a save that has its own by now: only removed)
                at.write_text('co') if cut and at.stat().st_nlink == 1 else at.unlink()
            left = [at for at in left if at.exists()]
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new), MINE, n)
            self.assertEqual({at.read_text() for at in left}, {'co'} if left else set(), n)
            self.assertTrue(self.noted(old, new))

    @unittest.skipIf(os.name == 'nt', 'nobody can there')
    def test_its_own_files_changed_under_its_hands(self):
        """Each at every line, another program's file in its place: that one stays, and the save is copied all the same. Only just
        before the line that removes the name it goes: Linux has no way to remove a file but by its name (new_file.py)."""
        found, removed = 0, set()
        for text, links in (('independent', True), (MINE[SAVE][:3], False)):
            drive = self.on_a_drive(links)
            drive.__enter__()
            self.addCleanup(drive.__exit__, None, None, None)
            for n in range(1, self.lines() + 1, STEP):
                old, new = self.folders()
                theirs = []
                def write():
                    for at in new.glob('Named saves/one.sav.*.tmp'):
                        at.unlink()
                        at.write_text(text)
                        theirs.append(at)
                at = At(n, write)
                self.assertEqual(self.carry(old, new, at), 0, n)
                got = self.files(new, all=True)
                self.all_there(MINE, got, n)
                if theirs and text not in got.values():
                    removed.add(at.line.strip())
                elif theirs:
                    found += 1
        self.assertGreater(found, 50 // STEP)
        self.assertLessEqual(removed, {'os.remove(self.at)'})

    def test_a_name_of_its_own_that_another_program_has(self):
        """#429: it wasn't made by the copy, so it isn't removed."""
        real, carry_mod.secrets.token_hex = carry_mod.secrets.token_hex, lambda n: '0' * 12
        drive = self.every_drive()[-1]
        try:
            with drive:
                put(self.new, {SAVE + '.000000000000.tmp': 'independent'})
                self.assertEqual(self.carry(self.old, self.new), 1)
                self.assertEqual(self.files(self.new, all=True), {SAVE + '.000000000000.tmp': 'independent'})
        finally:
            carry_mod.secrets.token_hex = real
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new, all=True), {**MINE, SAVE + '.000000000000.tmp': 'independent'})

    @unittest.skipIf(os.name == 'nt', 'nobody can there')
    def test_only_the_very_file_it_made_is_its_own(self):
        """Another's in its place, though with the same bytes, or its own with other bytes in it: neither named nor removed."""
        put(self.new, {'from': 'mine'})
        at = self.new / 'x.000000000000.tmp'
        for change in (lambda: replace(self.new, {at.name: 'mine'}), lambda: replace(self.new, {at.name: 'other'}), lambda: at.write_text('other')):
            for drive in self.every_drive()[1:]:
                with drive:
                    own = carry_mod.Own(str(self.new / 'from'), str(at))
                    self.assertTrue(own.ours() and own.whole())
                    change()
                    there = at.read_text()
                    with self.assertRaises(FileNotFoundError):
                        own.name(str(self.new / 'x'))
                    own.close()
                self.assertEqual((at.read_text(), (self.new / 'x').exists()), (there, False))
                at.unlink()

    @unittest.skipUnless(os.name == 'nt', 'Linux gives it no name')
    def test_nobody_else_has_its_own_files(self):
        """#438 on Windows: while it is made no other program can write in it, take its name or remove it."""
        put(self.new, {'from': 'mine', 'other': 'other'})
        at = self.new / 'x.tmp'
        own = carry_mod.Own(str(self.new / 'from'), str(at))
        for do in (lambda: at.write_text('other'), at.unlink, lambda: os.replace(self.new / 'other', at), lambda: os.rename(at, self.new / 'y')):
            self.assertRaises(PermissionError, do)
        own.name(str(self.new / 'x'))
        self.assertEqual(self.files(self.new, all=True), {'from': 'mine', 'other': 'other', 'x': 'mine'})
        self.assertEqual(int((self.new / 'x').stat().st_mtime), int((self.new / 'from').stat().st_mtime))
        carry_mod.Own(str(self.new / 'from'), str(at)).close()
        self.assertFalse(at.exists())

    def test_files_and_lists_that_look_like_a_copy_s_own(self):
        """#428, #430, #433: nothing left there is read or moved, whatever its name."""
        theirs = {'Journal/player.123456abcdef.tmp': 'personal', SAVE + '.000000000000.tmp': 'another', 'carrying-over-ready.json': '{',
                  'carrying-over.json': '{"token": "000000000000", "files": ["%s"]}' % SAVE.replace('one', 'one2')}
        put(self.new, theirs)
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new, all=True), {**MINE, **theirs})

    def test_a_save_there_from_the_start_is_kept_beside_the_copy(self):
        """The player may delete the old folder once all is noted as copied. A map's second one isn't loaded: the mods bring theirs."""
        put(self.old, {'areas/sl/isle.json': 'mine', 'areas/sl/mine.json': 'm'})
        there = {SAVE: 'played here', 'settings.json': MINE['settings.json'], 'areas/sl/isle.json': 'the new release\'s', OLDER: 'mine too'}
        put(self.new, there)
        for _ in range(2):
            self.assertEqual(self.carry(self.old, self.new), 0)
            self.assertEqual(self.files(self.new), {**MINE, **there, 'Named saves/Older version 2 - one.sav': MINE[SAVE], 'areas/sl/mine.json': 'm',
                                                    'areas/sl/Older version - isle.json.kept': 'mine'})
            (self.new / carry_mod.NOTE).unlink()                         # (and a second run makes no third one)

    def test_the_loader_does_not_take_it_for_its_own_copy_of_a_slot(self):
        """It removes a slot's earlier copy, whatever its name, where its list says that it is its own (the mod's
        dsloader/namedsaves.py, COPY and sync). The old one's list never holds in the new one."""
        slot = re.compile(r'(?i)^Page \d+ slot \d+ - .*\.SAV$')
        put(self.old, {'Named saves/Page 1 slot 01 - Tyr.SAV': 'old', 'Named saves/copied-from.json': '{"1-1": ["old", "1"]}'})
        for here, name in (({}, 'Page 1 slot 01 - Tyr.SAV'), ({'Page 1 slot 01 - Tyr.SAV': 'new'}, None),
                           ({'Page 1 slot 01 - Draj.SAV': 'new', 'copied-from.json': '{"1-1": ["new", "2"]}'}, None)):
            _, new = self.folders()
            put(new, {'Named saves/' + n: text for n, text in here.items()})
            self.assertEqual(self.carry(self.old, new), 0)
            got = {n: (new / 'Named saves' / n).read_text() for n in os.listdir(new / 'Named saves')}
            self.assertEqual({n: text for n, text in got.items() if slot.match(n) or n == 'copied-from.json'}, here or {name: 'old'})
            self.assertEqual(got[name or 'Older version - Page 1 slot 01 - Tyr.SAV'], 'old')
            self.assertIn('Older version - copied-from.json', got)

    # ---- the copy stops
    def test_stopped_at_any_line_the_next_run_completes_it(self):
        """#395, #410: on the same drive and with the Named saves on another; the old one played on meanwhile, or not."""
        there = tempfile.gettempdir()
        for drive in [None] + [there] * bool(MEMORY and os.stat(MEMORY).st_dev != os.stat(there).st_dev):
            for n, old, new in self.every_stop(drive):
                now = LATER if n % 2 else MINE
                noted, was = self.noted(old, new), self.files(new)
                replace(old, now)
                self.assertEqual(self.carry(old, new), 0)
                got = self.files(new)
                self.assertTrue(self.noted(old, new))
                self.assertLessEqual(was.items(), got.items(), (drive, n))
                if noted or now == MINE:
                    self.assertEqual(got, MINE, (drive, n))
                else:
                    self.all_there(LATER, got, (drive, n))
                    self.assertLessEqual(len(got), len(LATER) + len(was), (drive, n))

    def test_the_new_one_s_drive_of_saves_is_off(self):
        """Nothing is noted, nor left there; once it is back all is well."""
        there = tempfile.TemporaryDirectory()
        self.addCleanup(there.cleanup)
        lead(self.new / 'Named saves', Path(there.name) / 'saves')
        self.assertEqual(self.carry(self.old, self.new), 1)
        self.assertEqual((self.files(self.new, all=True), self.noted(self.old, self.new)), ({}, False))
        os.mkdir(there.name + '/saves')
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    def test_the_new_one_s_saves_go_away_meanwhile(self):
        """At every line: they are found missing before the note is written, or were there when it was."""
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            seen = []
            def away():
                if (new / 'Named saves').exists():
                    seen.append(self.files(new))
                    os.rename(new / 'Named saves', new / 'away')
            code = self.carry(old, new, At(n, away))
            self.assertEqual(self.noted(old, new), code == 0, n)
            if not code and not (new / SAVE).exists():
                self.assertEqual(seen[0][SAVE], MINE[SAVE], n)
            self.assertIn(code, (0, 1, 4), n)

    def test_no_room(self):
        """At every write: nothing of it is left, and the next run is a whole one."""
        real, wrong = os.fsync, []
        for fails in range(1, 20):
            old, new = self.folders()
            calls = []
            def full(fd):
                calls.append(fd)
                if len(calls) == fails:
                    raise OSError(28, 'no room')
                real(fd)
            carry_mod.os.fsync = full
            try:
                code = self.carry(old, new)
            finally:
                carry_mod.os.fsync = real
            wrong.append(code)
            self.assertEqual([at for at in self.files(new, all=True) if at.endswith('.tmp')], [])
            if fails <= len(MINE) + 1:                                   # (the first is the note's room)
                self.assertEqual((code, self.files(new)), (1, {}))
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new, all=True), MINE)
        self.assertEqual((wrong[0], wrong[-1]), (1, 0))

    @unittest.skipIf(os.name == 'nt', 'folders are not flushed there')
    def test_the_drive_fails_as_the_names_are_flushed(self):
        """#431: at any one of them, it is not noted, and the next run goes over it again. A drive that has no such thing is no error."""
        real = os.fsync
        for number, done in ((errno.EIO, False), (errno.ENOSPC, False), (errno.EINVAL, True)):
            for fails in range(1, 9):
                old, new = self.folders()
                folders = []
                def fsync(fd):
                    if os.path.isdir(f'/proc/self/fd/{fd}'):
                        folders.append(fd)
                        if len(folders) == fails:
                            raise OSError(number, 'directory write failed')
                    real(fd)
                carry_mod.os.fsync = fsync
                try:
                    code = self.carry(old, new)
                finally:
                    carry_mod.os.fsync = real
                failed = len(folders) >= fails and not done
                self.assertEqual((code, self.noted(old, new)), (1, False) if failed else (0, True), (number, fails))
                if fails == 1:
                    self.assertTrue(folders)
                carry_mod.os.fsync = lambda fd: (folders.append(fd), real(fd))
                folders.clear()
                try:
                    self.assertEqual(self.carry(old, new), 0)
                finally:
                    carry_mod.os.fsync = real
                self.assertEqual(self.files(new, all=True), MINE)
                self.assertTrue(folders or not failed)                   # (also what the first run put there)

    @unittest.skipIf(os.name == 'nt', 'there Own has done it, and a name has no such thing')
    def test_what_an_earlier_run_put_there_is_flushed_too(self):
        """That run may have been cut off before it was on the disk; and the note itself."""
        def no_note(real):
            def fails(*a):
                raise OSError('the computer went off')
            return fails
        with self.patched(carry_mod, 'finish', no_note):
            self.assertEqual(self.carry(self.old, self.new), 1)
        self.assertEqual(self.files(self.new), MINE)
        flushed = set()
        def fsync(real):
            return lambda fd: (flushed.add(os.readlink(f'/proc/self/fd/{fd}')), real(fd))
        with self.patched(carry_mod.os, 'fsync', fsync):
            self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual({str(self.new / name) for name in [*MINE, carry_mod.NOTE, 'Named saves', '.']} - {os.path.normpath(at) for at in flushed}, set())

    # ---- the note
    def test_a_note_there_is_no_room_for(self):
        class Full(io.FileIO):
            def write(self, text):
                return super().write(text[:5])
        put(self.new, {'note': '/other\n/cut'})
        with Full(self.new / 'note', 'r+') as note, self.assertRaises(OSError), carry_mod.room_for(note, [b'/some/where']):
            self.fail()
        self.assertEqual((self.new / 'note').read_text(), '/other\n/cut')

    def test_a_note_whose_last_step_fails(self):
        """It isn't noted then, and where that can't be undone the line is there, for dsun to find (settle_older_mod)."""
        for undone in (True, False):
            old, new = self.folders()
            def last(real):
                def finish(note, *lines):
                    carry_mod.finish = real
                    note.truncate = lambda *a: (_ for _ in ()).throw(OSError()) if not undone else type(note).truncate(note, *a)
                    with self.patched(carry_mod.os, 'fsync', lambda real: lambda fd: (_ for _ in ()).throw(OSError(errno.EIO, 'it failed'))):
                        real(note, *lines)
                return finish
            with self.patched(carry_mod, 'finish', last):
                self.assertEqual(self.carry(old, new), 1)
            self.assertEqual(self.noted(old, new), not undone)
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new), MINE)

    @unittest.skipUnless(os.path.exists('/dev/full'), 'no such device')
    def test_a_log_there_is_no_room_for(self):
        """The exit code tells what was done all the same."""
        for code in (0, 4):
            with open('/dev/full', 'w') as full, open(self.old / SAVE) if code == 0 else open(self.old / SAVE, 'a'):
                self.assertEqual(subprocess.run([sys.executable, carry_mod.__file__, '--from', self.old, '--to', self.new, '--done',
                                                 os.fsencode(self.old).hex()], stderr=full).returncode, code)
            shutil.rmtree(self.new)

    @unittest.skipIf(os.name == 'nt', 'an open file is not moved there')
    def test_a_note_changed_as_it_is_opened(self):
        """#423, between the look and the opening: a link, one to nothing, another file."""
        for number in range(3):
            old, new = self.folders()
            put(new, {'personal.sav': 'SAVEGAME'})
            note = new / carry_mod.NOTE
            def opens(real):
                def swapped(at, *a, **k):
                    if at != str(note):
                        return real(at, *a, **k)
                    if number < 2:
                        note.symlink_to(['personal.sav', 'none'][number])
                        return real(at, *a, **k)
                    fd = real(at, *a, **k)
                    note.unlink()
                    os.rename(new / 'personal.sav', note)
                    return fd
                return swapped
            with self.patched(carry_mod.os, 'open', opens):
                self.assertNotEqual(self.carry(old, new), 0)
            self.assertEqual({at.name: at.read_bytes() for at in new.iterdir() if at.is_file()},
                             [{'personal.sav': b'SAVEGAME', note.name: b'SAVEGAME'}, {'personal.sav': b'SAVEGAME'}, {note.name: b'SAVEGAME'}][number])

    def test_a_line_cut_off_in_the_note_is_none(self):
        """#417: a cut off line, whatever it has, is not made whole by the next copy's."""
        other = self.old.parent / 'other'
        for cut in (os.fsencode(self.old), os.fsencode(self.old)[:-1], b'x'):
            for before in (b'', b'/some/where\n'):
                old, new = self.folders()
                put(other, {'Journal/one.json': 'j'})
                (new / carry_mod.NOTE).write_bytes(before + cut)
                self.assertEqual(self.carry(other, new), 0)
                self.assertEqual((new / carry_mod.NOTE).read_bytes(), before + cut + b'\0\n' + os.fsencode(other) + b'\n')
                self.assertFalse(self.noted(self.old, new))
                self.assertEqual(self.carry(self.old, new), 0)
                self.assertEqual(self.files(new), {**MINE, 'Journal/one.json': 'j'})

    def test_a_note_that_is_another_file_of_the_player_s(self):
        """#423: a link to it, or a second name of it. It is as it was, and nothing is taken for copied."""
        for name, link in (('link', lambda a, b: b.symlink_to(a)), ('name', lambda a, b: os.link(a, b)), ('nothing', lambda a, b: b.symlink_to('none'))):
            old, new = self.folders()
            put(new, {'personal.sav': 'SAVEGAME'})
            try:
                link(new / 'personal.sav', new / carry_mod.NOTE)
            except OSError:
                self.assertEqual(os.name, 'nt')                          # (a link is for administrators there)
                continue
            if name == 'name':                                           # (made anew under the note's name: a backup's by hard links)
                self.assertEqual(self.carry(old, new), 0)
                self.assertTrue(self.noted(old, new))
                self.assertEqual((new / 'personal.sav').read_text(), 'SAVEGAME')
                continue
            self.assertEqual(self.carry(old, new), 1, name)
            self.assertEqual(self.files(new, all=True), {'personal.sav': 'SAVEGAME'})
            (new / carry_mod.NOTE).unlink()
            self.assertEqual(self.carry(old, new), 0)

    # ---- another program writes in the old folder
    def test_a_save_half_written_in_the_old_one_is_not_copied(self):
        """#416: its writer pauses with the file open; then it is whole."""
        for n in range(0, self.lines(), STEP):
            old, new = self.folders()
            writer = []
            def write():
                writer.append(open(old / SAVE, 'w'))
                writer[0].write('ori')
                writer[0].flush()
            if n:
                code = self.carry(old, new, At(n, write))
            else:
                write()
                code = self.carry(old, new)
            self.assertIn(code, (0, carry_mod.Busy.code) if n else (carry_mod.Busy.code,), n)
            self.assertLessEqual(self.files(new).items(), MINE.items(), n)    # (whole ones only)
            self.assertEqual(self.noted(old, new), not code, n)
            writer[0].write('ginal game')
            writer[0].close()
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new), MINE, n)

    @unittest.skipIf(os.name == 'nt', 'there one says it alone')
    def test_a_save_and_the_loader_s_own_file_open_to_write(self):
        """#427: the second doesn't make the first one a drive's fault."""
        put(self.old, {'dsloader/__init__.py': ''})
        with open(self.old / 'dsloader/__init__.py', 'a'), open(self.old / SAVE, 'w') as f:
            f.write('co')
            f.flush()
            self.assertEqual(self.carry(self.old, self.new), 4)
            f.write('mplete')
        self.assertEqual(self.files(self.new), {})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, SAVE: 'complete'})

    def test_a_save_changed_as_it_is_read_is_not_copied_mixed(self):
        """#416: written over in place, with the time it had."""
        a, b = 'A' * (2 << 20), 'B' * (2 << 20)
        for n in range(1, self.lines() + 9, 3):    # (slow: the saves are of more than one read)
            old, new = self.folders()
            put(old, {SAVE: a})
            def write():
                was = os.stat(old / SAVE)
                put(old, {SAVE: b})
                os.utime(old / SAVE, ns=(was.st_atime_ns, was.st_mtime_ns))
            self.assertEqual(self.carry(old, new, At(n, write)), 0)
            got = self.files(new)
            self.assertIn(got[SAVE], (a, b), n)
            self.assertIn(got.get(OLDER, b), (a, b), n)

    def test_the_old_folder_s_files_are_of_one_moment(self):
        """The older one is running: its last, if it came in time."""
        early = 0
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            self.assertEqual(self.carry(old, new, At(n, lambda: replace(old, LATER))), 0)
            got = self.files(new)
            early += got == LATER
            if got not in (MINE, LATER):      # (it came once the names were given: both are there)
                self.all_there(MINE, got, n)
                self.all_there(LATER, got, n)
        self.assertGreater(early, 50 // STEP)

    def test_a_save_written_in_the_old_one_once_the_names_are_given(self):
        """The one before it is there by then: both are kept, or the note would be of a save that isn't there."""
        def flushes(real):
            return lambda *a: (real(*a), replace(self.old, LATER))
        with self.patched(carry_mod, 'flush_all', flushes):
            self.assertEqual(self.carry(self.old, self.new), 0)
        got = self.files(self.new)
        self.all_there(MINE, got)
        self.all_there(LATER, got)

    def test_a_save_changed_as_it_is_copied_and_back(self):
        """Both looks at the old folder find the same, and the copy isn't that."""
        done = []
        def inits(real):
            def init(own, source, at):
                if source == str(self.old / SAVE) and not done:
                    done.append(put(self.old, {SAVE: 'for a moment'}))
                    real(own, source, at)
                    put(self.old, {SAVE: MINE[SAVE]})
                else:
                    real(own, source, at)
            return init
        with self.patched(carry_mod.Own, '__init__', inits):
            self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertTrue(done)
        self.assertEqual(self.files(self.new, all=True), MINE)

    def test_the_old_one_is_playing(self):
        """Its Loader holds the lock on its game: game.lock beside settings.json (the mod's dsloader/launch.py, GAME_LOCK)."""
        put(self.old, {'game.lock': '1 the Loader\n'})
        with open(self.old / 'game.lock', 'r+b') as f:
            self.assertTrue(carry_mod.lock(f.fileno(), 5))
            self.assertEqual(self.carry(self.old, self.new), 4)
        self.assertEqual(self.files(self.new), {})
        def finishes(real):                                              # (#435: until it is noted)
            def finish(*a):
                with open(self.old / 'game.lock', 'r+b') as f:
                    self.assertFalse(carry_mod.lock(f.fileno(), 0))
                real(*a)
            return finish
        with self.patched(carry_mod, 'finish', finishes):
            self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    @unittest.skipIf(os.name == 'nt', 'nobody can there')
    def test_a_copy_damaged_before_the_first_has_its_name(self):
        """#440: none gets one then."""
        looks = []
        def files(real):
            def look(old):
                got = real(old)
                looks.append(1)
                if len(looks) == 2:
                    self.assertEqual(self.files(self.new), {})
                    for at in self.new.glob(SAVE + '.*.tmp'):
                        at.write_text('co')
                return got
            return look
        named = []
        def names(real):
            return lambda own, to: (named.append(len(looks)), real(own, to))
        with self.every_drive()[-1], self.patched(carry_mod.Old, 'files', files), self.patched(carry_mod.Own, 'name', names):
            self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)
        self.assertGreater(min(named), 2)

    @unittest.skipIf(os.name == 'nt', 'nobody can there')
    def test_a_copy_changed_in_the_moment_it_gets_its_name(self):
        """#438: the save gets it all the same, and the other program's file stays. Where only a rename can name it (FAT) that
        one has the name then, and the save is there too."""
        for links, at_last in ((True, {SAVE: MINE[SAVE]}), (False, {SAVE: 'other', OLDER: MINE[SAVE]})):
            old, new = self.folders()
            done = []
            def swap(real):
                def swapped(at, to):
                    if to == str(new / SAVE) and not done:
                        done.append(next(new.glob(SAVE + '.*.tmp')))
                        replace(new, {os.path.relpath(done[0], new): 'other'})
                    real(at, to)
                return swapped
            with self.on_a_drive(links), self.patched(new_file, 'second_name' if links else 'rename', swap):
                self.assertEqual(self.carry(old, new), 0)
            got = self.files(new, all=True)
            self.assertEqual('other' in got.values(), True)
            self.assertEqual({name: text for name, text in got.items() if not name.endswith('.tmp')}, {**MINE, **at_last})

    def test_saves_to_put_back_turn_up_meanwhile(self):
        """#396, and in any case (#432)."""
        put(self.old, {'Area-test-saves/saves.JSON': '{}'})
        self.assertEqual((self.carry(self.old, self.new), self.files(self.new)), (3, {}))
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            code = self.carry(old, new, At(n, lambda: put(old, {carry_mod.PENDING: '{}'})))
            self.assertIn(code, (0, 3), n)
            self.assertEqual(self.noted(old, new), not code, n)
            self.assertIn(self.files(new), (MINE,) if not code else ({}, MINE), n)

    # ---- what can't be reached
    def test_saves_on_a_drive_that_is_off(self):
        """#424: not taken for a folder that isn't there. The folder of saves, one in it, the mod's own."""
        drive = self.old.parent / 'drive'
        put(drive, {'three.sav': 'three'})
        for link, there in (('Named saves/far', 'Named saves/far/three.sav'), ('Journal', 'Journal/three.sav'), ('areas', None),
                            *[('Named saves/three.sav', 'Named saves/three.sav')] * (os.name != 'nt')):    # (a file's link is for administrators there)
            for again in range(2):
                old, new = self.folders()
                (old / link).symlink_to(drive / 'three.sav') if link.endswith('.sav') else lead(old / link, drive)
                os.rename(drive, f'{drive}-off')
                self.assertEqual((self.carry(old, new), self.files(new), self.noted(old, new)), (5, {}, False), link)
                os.rename(f'{drive}-off', drive)
                self.assertEqual(self.carry(old, new), 0, link)
                self.assertEqual(self.files(new), {**MINE, **({there: 'three'} if there else {})})

    def test_a_drive_that_leaves_an_empty_folder(self):
        """A place for a drive on Linux is there without it. A folder of the old one's own may be empty."""
        drive = self.old.parent / 'drive'
        drive.mkdir()
        lead(self.old / 'Journal', drive)
        self.assertEqual((self.carry(self.old, self.new), self.noted(self.old, self.new)), (5, False))
        self.assertEqual((self.carry(self.old, self.new, None, '--rest'), self.files(self.new)), (5, MINE))
        put(drive, {'one.json': 'j'})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, 'Journal/one.json': 'j'})
        old, new = self.folders()
        (old / 'Journal').mkdir()
        self.assertEqual(self.carry(old, new), 0)

    def test_the_old_folder_s_own_drive_leaves_an_empty_folder(self):
        os.rename(self.old, self.old.parent / 'off')
        self.old.mkdir()
        for more in ((), ('--rest',)):
            self.assertEqual((self.carry(self.old, self.new, None, *more), self.noted(self.old, self.new)), (5, False))
        self.old.rmdir()
        os.rename(self.old.parent / 'off', self.old)
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    @unittest.skipIf(os.name == 'nt', 'links are for administrators there')
    def test_a_save_s_link_to_a_drive_that_is_off_with_a_loader_s_file_s_name(self):
        """A save may be called "Party.lock": only a plain file of such a name is the Loader's own."""
        put(self.old, {'Named saves/plain.lock': '1', 'Named saves/plain.tmp': 'half'})
        self.assertEqual((self.carry(self.old, self.new), self.files(self.new)), (0, MINE))
        for name in ('Party.lock', 'Party.tmp'):
            old, new = self.folders()
            (old / 'Named saves' / name).symlink_to(old.parent / 'off/Party.sav')
            self.assertEqual((self.carry(old, new), self.noted(old, new)), (5, False), name)
            (old.parent / 'off/Party').mkdir(parents=True)
            (old / 'Named saves' / name).unlink()
            put(old.parent / 'off/Party', {'one.sav': 'far'})
            (old / 'Named saves' / name).symlink_to(old.parent / 'off/Party')
            self.assertEqual((self.carry(old, new), self.files(new)), (0, {**MINE, f'Named saves/{name}/one.sav': 'far'}), name)

    def test_a_loader_s_temporary_file_that_comes_and_goes(self):
        """It is no save that went away."""
        for n in range(1, self.lines() + 1, max(STEP, 5)):
            old, new = self.folders()
            put(old, {'Named saves/x.tmp': 'half', 'settings.json.tmp': 'half'})
            def goes():
                (old / 'Named saves/x.tmp').unlink()
                (old / 'settings.json.tmp').unlink()
            self.assertEqual((self.carry(old, new, At(n, goes)), self.files(new)), (0, MINE), n)

    @unittest.skipIf(os.name == 'nt', "Linux's way")
    def test_the_old_one_is_playing_on_a_network_drive(self):
        """Linux gives a file that is only open to be read no exclusive lock there."""
        import fcntl
        put(self.old, {'game.lock': '1 the Loader\n'})
        def network(real):
            def flock(fd, how):
                if how & fcntl.LOCK_EX and fcntl.fcntl(fd, fcntl.F_GETFL) & os.O_ACCMODE == os.O_RDONLY:
                    raise OSError(errno.EBADF, 'Bad file descriptor')
                return real(fd, how)
            return flock
        with self.patched(fcntl, 'flock', network):
            with open(self.old / 'game.lock', 'r+b') as f:
                self.assertTrue(carry_mod.lock(f.fileno(), 5))
                self.assertEqual(self.carry(self.old, self.new), 4)
            self.assertEqual(self.carry(self.old, self.new), 0)

    def test_the_old_one_starts_that_has_never_made_its_lock(self):
        """At every line: its Loader makes the lock and holds it, and what is saved then is copied too, before the note."""
        late = 0
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            held, before = [], []
            def starts():
                before.append(self.noted(old, new))
                put(old, {'game.lock': '1 the Loader\n'})
                held.append(open(old / 'game.lock', 'r+b'))
                carry_mod.lock(held[0].fileno(), 0)
                put(old, {'Named saves/late.sav': 'late'})
            code = self.carry(old, new, At(n, starts))
            for f in held:
                f.close()
            if code:
                late += 1
                self.assertEqual((code, self.noted(old, new)), (4, False), n)
            elif held and not before[0] and 'Named saves/late.sav' not in self.files(new, all=True):
                self.assertLess(self.lines() - n, 60, n)                     # (in the last steps, with the line about to be written)
        self.assertGreater(late, 50 // STEP)

    def test_a_lock_that_is_no_file(self):
        (self.old / 'game.lock').mkdir()
        self.assertEqual(self.carry(self.old, self.new), 0)
        if hasattr(os, 'mkfifo'):
            old, new = self.folders()
            os.mkfifo(old / 'game.lock')
            self.assertEqual(self.carry(old, new), 0)

    def test_a_drive_that_contradicts_itself(self):
        """It says that a name is taken, and that nothing is there: this ends, and says that it isn't copied."""
        def taken(real):
            def name(self, to, over=False):
                raise FileExistsError(errno.EEXIST, 'there already', to)
            return name
        with self.patched(carry_mod.Own, 'name', taken):
            self.assertEqual((self.carry(self.old, self.new), self.noted(self.old, self.new)), (4, False))
        self.assertEqual(self.files(self.new), {})

    @unittest.skipIf(os.name == 'nt', "the old one can't have such names there")
    def test_a_name_that_the_new_drive_can_t_have(self):
        """A memory card's takes no colon, and some no long names: the save is there under one it can have, once."""
        odd = {'Named saves/Before Tyr 12:30.sav': 'at noon', 'Named saves/act: two/a?.sav': 'deep', 'Named saves/' + 'n' * 200 + '.sav': 'long'}
        at_last = {'Named saves/Before Tyr 12_30.sav': 'at noon', 'Named saves/act_ two/a_.sav': 'deep', 'Named saves/' + 'n' * 116 + '.sav': 'long'}
        put(self.old, odd)
        def refuses(real, which=0):
            def do(*a, **k):
                at = os.fsdecode(a[which]) if not isinstance(a[which], int) else ''
                if at.startswith(str(self.new)) and (set(at) & set(':?') or any(len(part) > 150 for part in at.split('/'))):
                    raise OSError(errno.ENAMETOOLONG if len(at) > 170 else errno.EINVAL, 'no such name here', at)
                return real(*a, **k)
            return do
        for look, drive in [(look, drive) for look in (False, True) for drive in self.every_drive()]:
            shutil.rmtree(self.new)
            self.new.mkdir()
            (self.old / 'Named saves/new.sav').unlink(missing_ok=True)
            with drive, self.patched(new_file.os, 'lstat', lambda real: refuses(real) if look else real), self.patched(carry_mod.os, 'mkdir', refuses), self.patched(new_file, 'second_name', lambda real: refuses(real, 1)), \
                    self.patched(new_file, 'move', lambda real: refuses(real, 1)), self.patched(new_file.os, 'open', refuses):
                self.assertEqual((self.carry(self.old, self.new), self.files(self.new, all=True)), (0, {**MINE, **at_last}))
                (self.new / carry_mod.NOTE).unlink()
                put(self.old, {'Named saves/new.sav': 'since'})
                self.assertEqual((self.carry(self.old, self.new), self.files(self.new, all=True)), (0, {**MINE, **at_last, 'Named saves/new.sav': 'since'}))

    def test_nothing_that_hides_an_error(self):
        """os.path's looks, and glob, say of a drive that fails that nothing is there: these tools have their own (new_file.kind)."""
        for tool in (carry_mod, new_file, sys.modules['start_mod']):
            text = Path(tool.__file__).read_text()
            self.assertEqual(re.findall(r'os\.path\.(?:is(?:file|dir|link|mount|junction)|l?exists)\((?!\'/proc)|\bglob\.', text), [], tool.__name__)

    def test_an_empty_place_for_a_drive(self):
        (self.old / 'Journal').mkdir()
        with self.patched(carry_mod, 'elsewhere', lambda real: lambda at: at == str(self.old / 'Journal') or real(at)):
            self.assertEqual((self.carry(self.old, self.new), self.noted(self.old, self.new)), (5, False))
        self.assertEqual(self.carry(self.old, self.new), 0)

    def test_a_folder_of_the_old_one_that_goes_away_as_it_is_copied(self):
        """#434, at every line: the next try finds fewer files, and that isn't all of them."""
        missed = 0
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            met, before = [], []
            def names(real):
                def look(self, folder=''):
                    got = real(self, folder)
                    met.extend(got)
                    return got
                return look
            def away():
                os.rename(old / 'Named saves', old.parent / 'away')
                before.append('Named saves' in met)
            with self.patched(carry_mod.Old, 'names', names):
                code = self.carry(old, new, At(n, away))
            if not before[0]:                                                # (gone before it was ever listed)
                continue
            if SAVE not in self.files(new):
                missed += 1
                self.assertEqual((code, self.noted(old, new)), (4, False), n)
            os.rename(old.parent / 'away', old / 'Named saves')
            self.assertEqual(self.carry(old, new), 0, n)
            self.assertEqual(self.files(new), MINE, n)
        self.assertGreater(missed, 50 // STEP)

    def test_a_save_of_the_old_one_after_the_copy_is_noted_only(self):
        """#435, at every line: whoever has the old Loader's lock before then has what is saved copied too."""
        locked = 0
        for n in range(1, self.lines({'game.lock': ''}) + 1, STEP):
            old, new = self.folders()
            put(old, {'game.lock': ''})
            saved = []
            def plays():
                with open(old / 'game.lock', 'r+b') as f:
                    if not carry_mod.lock(f.fileno(), 0):
                        return
                    saved.append(self.noted(old, new))
                    replace(old, {SAVE: 'played on', 'Named saves/three.sav': 'three'})
            code = self.carry(old, new, At(n, plays))
            self.assertEqual((code, self.noted(old, new)), (0, True), n)
            if saved == [False]:
                locked += 1
                self.all_there({**MINE, SAVE: 'played on', 'Named saves/three.sav': 'three'}, self.files(new), n)
        self.assertGreater(locked, 20 // STEP)

    def test_a_save_of_an_old_one_opened_and_closed_as_it_is_noted(self):
        """At every line, by a Loader that had made no game.lock: noted only with that save, or before it."""
        seen = 0
        for n in range(1, self.lines() + 1, STEP):
            old, new = self.folders()
            was = []
            def saves():
                was.append(self.noted(old, new))
                replace(old, {SAVE: 'played on'})
            at = At(n, saves)
            self.assertEqual(self.carry(old, new, at), 0, n)
            if 'played on' in self.files(new).values():
                seen += was[0]
            else:                                                        # (after the last look at it)
                self.assertTrue(was[0], (n, at.line))
        self.assertGreater(seen, 5 // STEP)

    def test_the_others_are_noted_with_the_one_that_was_picked(self):
        """The player isn't asked about them again, and nothing of theirs is copied or read. Stopped at every line, none is noted
        before the one that was picked."""
        others = [b'/games/one', b'/games/two\xff']
        more = [a for line in others for a in ('--done', line.hex())]
        def noted(new):
            lines = (new / carry_mod.NOTE).read_bytes().split(b'\n') if (new / carry_mod.NOTE).exists() else []
            return [line in lines for line in others]
        class Stop(BaseException):
            pass
        def stop():
            raise Stop
        old, new = self.folders()
        at = At(0, None)
        self.assertEqual((self.carry(old, new, at, *more), noted(new), self.files(new)), (0, [True] * 2, MINE))
        for n in range(1, at.lines + 1, max(STEP, 5)):
            old, new = self.folders()
            with contextlib.suppress(Stop):
                self.carry(old, new, At(n, stop), *more)
            gc.collect()                                                 # (a stop closes all; Windows replaces no file that is open)
            self.assertLessEqual(any(noted(new)), self.noted(old, new), n)
            self.assertEqual((self.carry(old, new, None, *more), self.files(new)), (0, MINE), n)
        old, new = self.folders()
        lead(old / 'Named saves/far', old.parent / 'drive')
        self.assertEqual((self.carry(old, new, None, *more, '--rest'), noted(new)), (5, [False] * 2))

    def test_again_copies_what_was_played_since_it_was_noted(self):
        """The player went back to the old one, and then to the new one again. Without --again a noted one is done."""
        old, new = self.folders()
        self.assertEqual(self.carry(old, new), 0)
        replace(old, {SAVE: 'played on', 'Named saves/three.sav': 'three'})
        self.assertEqual((self.carry(old, new), self.files(new)), (0, MINE))
        self.assertEqual((self.carry(old, new, None, '--again'), self.noted(old, new)), (0, True))
        self.all_there({**MINE, SAVE: 'played on', 'Named saves/three.sav': 'three'}, self.files(new))
        self.assertEqual((new / carry_mod.NOTE).read_bytes(), os.fsencode(old) + b'\n')    # (noted once)

    def test_options_kept_beside_go_on_to_the_next(self):
        """Those that a copy put beside others stayed behind at the one after it."""
        old, new = self.folders()
        beside = {'Older version - settings.json': 'months', 'Older version 2 - settings.json': 'spring', 'Older version - settings.json.bad': 'bad'}
        put(old, {**beside, 'Older version - notes.txt': "none of the mod's"})
        self.assertEqual((self.carry(old, new), self.files(new)), (0, {**MINE, **beside}))

    def test_an_old_folder_picked_later_comes_beside(self):
        """Its line taken out of the note: what is there stays."""
        old, new = self.folders()
        other = old.parent / 'other'
        put(other, {**MINE, SAVE: 'another', 'Named saves/three.sav': 'three'})
        self.assertEqual((self.carry(old, new), self.carry(other, new)), (0, 0))
        self.assertEqual(self.files(new), {**MINE, 'Named saves/three.sav': 'three', OLDER: 'another'})

    def test_the_quests_reading_stays_with_its_journal(self):
        """It says how far a line of its own Journal went: beside another's it showed that one's quests wrong."""
        journal, reading = carry_mod.JOURNAL, carry_mod.READING
        for there, name in (({}, reading), ({journal: 'mine'}, reading), ({journal: 'begun anew'}, 'Journal/Older version - quests.json')):
            old, new = self.folders()
            put(old, {journal: 'mine', reading: 'at line 3'})
            put(new, there)
            for _ in range(2):
                self.assertEqual(self.carry(old, new), 0)
                self.assertEqual({k: v for k, v in self.files(new).items() if 'quests' in k}, {name: 'at line 3'}, there)
                (new / carry_mod.NOTE).unlink()

    def test_what_this_account_can_t_read(self):
        """A folder, a save or the lock: the player is told, and can start without it; it isn't noted. An error of the drive's is the same."""
        def refuse(call, at, number):
            def do(name, *args, **kw):
                if not isinstance(name, int) and os.path.normpath(os.fsdecode(name)) == str(at):
                    raise OSError(number, 'refused', name)
                return call(name, *args, **kw)
            return do
        for number in (errno.EACCES, errno.EIO):
            for what, left in (('Named saves', SAVE), (SAVE, SAVE), (carry_mod.GAME_LOCK, None), ('', '')):
                old, new = self.folders()
                put(old, {carry_mod.GAME_LOCK: '1'})
                at = old / what if what else old
                patches = [mock.patch.object(os, 'listdir', refuse(os.listdir, at, number)),
                           mock.patch('builtins.open', refuse(open, at, number))]
                for p in patches:
                    p.start()
                try:
                    self.assertEqual((self.carry(old, new), self.files(new)), (5, {}), (what, number))
                    self.assertEqual((self.carry(old, new, None, '--rest'), self.noted(old, new)), (5, False), (what, number))
                finally:
                    for p in patches:
                        p.stop()
                self.assertEqual(self.files(new), {} if left == '' else {k: v for k, v in MINE.items() if k != left}, (what, number))
                self.assertEqual((self.carry(old, new), self.files(new)), (0, MINE))

    def test_the_old_one_s_drive_goes_off_at_any_line_with_rest(self):
        """Nothing is noted that wasn't copied, and the player starts."""
        old, new = self.folders()
        at = At(0, None)
        self.assertEqual(self.carry(old, new, at, '--rest'), 0)
        for n in range(1, at.lines + 1, STEP):
            old, new = self.folders()
            away = old.with_name('away')
            def off():
                with contextlib.suppress(OSError):                       # (Windows: not while a file there is open)
                    old.rename(away)
            code = self.carry(old, new, At(n, off), '--rest')
            self.assertIn(code, (0, 5), n)
            self.assertEqual(self.noted(old, new), code == 0, n)
            if code == 0:
                self.assertEqual(self.files(new), MINE, n)

    def test_a_save_as_the_last_look_ends(self):
        """The old Loader opened and closed after the files were read for the last time."""
        old, new = self.folders()
        looks, files = [], carry_mod.Old.files
        def last(self):
            found = files(self)
            looks.append(1)
            if len(looks) == 4:                                          # (before, once copied, once named, once noted)
                put(old, {'Named saves/later.sav': 'later'})
            return found
        with mock.patch.object(carry_mod.Old, 'files', last):
            self.assertEqual(self.carry(old, new), 0)
        self.assertEqual(self.files(new), {**MINE, 'Named saves/later.sav': 'later'})

    def test_the_player_starts_without_a_drive_that_is_off(self):
        """--rest: all that can be reached is copied, and nothing noted; once the drive is back, or its link removed, all is well."""
        for back in (True, False):
            old, new = self.folders()
            drive = old.parent / 'drive'
            lead(old / 'Named saves/far', drive)
            for _ in range(2):
                self.assertEqual(self.carry(old, new, None, '--rest'), 5)
                self.assertEqual((self.files(new), self.noted(old, new)), (MINE, False))
            if back:
                put(drive, {'three.sav': 'three'})
            else:
                (old / 'Named saves/far').unlink()
            self.assertEqual(self.carry(old, new, None, *['--rest'] * back), 0)
            self.assertEqual(self.files(new), {**MINE, **({'Named saves/far/three.sav': 'three'} if back else {})})
        old, new = self.folders()
        shutil.rmtree(old)
        self.assertEqual((self.carry(old, new, None, '--rest'), self.files(new)), (5, {}))

    def test_names_in_another_case(self):
        """#432: a mod from Windows on a drive that tells them apart. Two of one name are both kept."""
        old, new = self.old.parent / 'other', self.new
        put(old, {'named saves/one.sav': 'a', 'Settings.JSON': 's', 'Journal/one.json': 'j', 'DOS/ravitems.gff': 'i', 'DOS/WOTR-area-items.json': 'w', 'Areas/SL/mine.JSON': 'm',
                  'settings.json.BAD1': 'b'})
        want = {SAVE: 'a', 'settings.json': 's', 'Journal/one.json': 'j', 'dos/RAVITEMS.GFF': 'i', 'dos/wotr-area-items.json': 'w', 'areas/sl/mine.JSON': 'm', 'settings.json.bad1': 'b'}
        if not (old / 'named saveS').exists():                           # (a drive that tells them apart)
            put(old, {'Named saves/one.sav': 'first', 'settings.json': 'first'})
            want.update({SAVE: 'first', OLDER: 'a', 'settings.json': 'first', 'Older version - settings.json': 's'})
        self.assertEqual(self.carry(old, new), 0)
        self.assertEqual(self.files(new), want)

    def test_the_old_folder_goes_away_meanwhile(self):
        """#424, at every line: whole, or its folder of saves alone."""
        for part in ('', 'Named saves'):
            for n in range(1, self.lines() + 1, STEP):
                old, new = self.folders()
                noted = []
                def away():
                    noted.append(self.noted(old, new))
                    os.rename(old / part, str(old / part) + '-off')
                code = self.carry(old, new, At(n, away))
                self.assertEqual(self.noted(old, new), code == 0, n)
                if code or part:                                         # (a folder of saves that is no more is none)
                    self.assertLessEqual(self.files(new).items(), MINE.items(), n)
                if not code and not part:
                    self.assertEqual(self.files(new), MINE, n)
                if not self.noted(old, new):
                    os.rename(str(old / part) + '-off', old / part)
                    self.assertEqual(self.carry(old, new), 0)
                    self.assertEqual(self.files(new), MINE, n)

    # ---- the rest
    @unittest.skipIf(os.name == 'nt', "Windows' own drives say it right")
    def test_a_windows_share(self):
        """Its driver on Linux says of every file that somebody may be writing it, and the mod there is copied all the same."""
        dev = os.stat(self.old).st_dev
        def opens(kind):
            line = f'36 35 {os.major(dev)}:{os.minor(dev)} / /mnt rw,noatime shared:1 - {kind} //pc/share rw\n'
            def opened(at, *a, **k):
                return io.StringIO('1 0 999:9 / / rw - ext4 /dev/sda rw\n' + line) if at == '/proc/self/mountinfo' else open(at, *a, **k)
            return opened
        try:
            with open(self.old / SAVE, 'a'):
                for kind, code in (('ext4', 4), ('cifs', 0)):
                    carry_mod.open = opens(kind)
                    self.assertEqual(self.carry(self.old, self.new), code, kind)
        finally:
            del carry_mod.open
        self.assertEqual(self.files(self.new), MINE)

    def test_a_drive_that_takes_a_part_of_each_write(self):
        class Slow(io.FileIO):
            def write(self, part):
                return super().write(part[:5])
        carry_mod.open = lambda at, mode='r', *a, **k: Slow(at, mode) if mode == 'xb' else open(at, mode, *a, **k)
        try:
            self.assertEqual(self.carry(self.old, self.new), 0)
        finally:
            del carry_mod.open
        self.assertEqual(self.files(self.new, all=True), MINE)

    def test_the_time_of_a_save_is_kept(self):
        """The Loader sorts by it."""
        os.utime(self.old / SAVE, (10 ** 9, 10 ** 9))
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(int(os.stat(self.new / SAVE).st_mtime), 10 ** 9)

    def test_files_that_programs_leave_are_not_the_player_s(self):
        put(self.old, {'Named saves/one.sav.x1.tmp': 'half', 'Named saves/deep/saves.lock': '1'})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    def test_a_new_one_whose_saves_are_links_into_the_old_one(self):
        """They would go with the old folder: a file is copied, and a folder is refused, since the old one is only read."""
        if os.name != 'nt':                                              # (a file's link is for administrators there)
            (self.new / 'Named saves').mkdir()
            (self.new / SAVE).symlink_to(self.old / SAVE)
            self.assertEqual(self.carry(self.old, self.new), 0)
            self.assertEqual(self.files(self.new), {**MINE, OLDER: MINE[SAVE]})
        old, new = self.folders()
        lead(new / 'Named saves', old / 'Named saves')
        self.assertEqual(self.carry(old, new), 6)
        self.assertEqual((self.files(old), self.noted(old, new)), (MINE, False))
        old, new = self.folders()                                        # (#439: nor is a folder made there)
        (old / 'Journal').mkdir()
        lead(new / 'Named saves', old / 'Journal')
        (old / 'Named saves/sub').mkdir()
        os.rename(old / SAVE, old / 'Named saves/sub/one.sav')
        self.assertEqual((self.carry(old, new), os.listdir(old / 'Journal')), (6, []))
        old, new = self.folders()                                        # (nor is the mod that comes with --mod written there)
        put(old, {'areas/sl/m.json': 'mine'})
        put(old.parent / 'mod', {'SOURCE.txt': 'x', 'areas/sl/m.json': "the mod's"})
        (new / 'areas').mkdir()
        lead(new / 'areas/sl', old / 'areas/sl')
        self.assertEqual(self.carry(old, new, None, '--mod', str(old.parent / 'mod')), 6)
        self.assertEqual(self.files(old), {**MINE, 'areas/sl/m.json': 'mine'})
        old, new = self.folders()                                        # (the old one's is itself a link, to where they really are)
        os.rename(old / 'Named saves', old.parent / 'drive')
        lead(old / 'Named saves', old.parent / 'drive')
        lead(new / 'Named saves', old / 'Named saves')
        self.assertEqual(self.carry(old, new), 6)
        self.assertEqual((self.files(old), self.noted(old, new)), (MINE, False))
        old, new = self.folders()                                        # (both to there: they stay when the old one goes)
        os.rename(old / 'Named saves', old.parent / 'drive')
        lead(old / 'Named saves', old.parent / 'drive')
        lead(new / 'Named saves', old.parent / 'drive')
        self.assertEqual(self.carry(old, new), 0)
        self.assertEqual(self.files(new), MINE)

    def test_the_new_one_inside_the_old_one(self):
        """The program's folder may stand in the old mod's own."""
        new = self.old / 'darksun-recompiled/obsidian-edition'
        new.mkdir(parents=True)
        for _ in range(2):
            self.assertEqual(self.carry(self.old, new), 0)
            self.assertEqual(self.files(new), MINE)

    @unittest.skipIf(os.name == 'nt', "Windows' own rename does it on every drive")
    def test_drives_that_can_do_less(self):
        """A memory card, a network drive: the file is still put there whole, and never over another's."""
        for drive in self.every_drive()[1:]:
            with drive:
                old, new = self.folders()
                self.assertEqual(self.carry(old, new), 0)
                self.assertEqual(self.files(new, all=True), MINE)
                put(new, {'a': 'mine', 'b': 'theirs'})
                own = carry_mod.Own(str(new / 'a'), str(new / 'c'))
                with self.assertRaises(FileExistsError):
                    own.name(str(new / 'b'))
                own.close()
                self.assertEqual((new / 'b').read_text(), 'theirs')
                self.assertFalse((new / 'c').exists())

    def test_folders_that_are_links(self):
        """Their saves are copied too, and one that leads back up, or two to each other, is not walked for ever."""
        put(self.old.parent, {'elsewhere/three.sav': 'three'})
        lead(self.old / 'Named saves/far', self.old.parent / 'elsewhere')
        lead(self.old / 'Named saves/near', self.old.parent / 'elsewhere')
        lead(self.old / 'Named saves/ring', self.old / 'Named saves')
        lead(self.old.parent / 'elsewhere/on', self.old.parent / 'onward')
        put(self.old.parent, {'onward/four.sav': 'four'})
        lead(self.old.parent / 'onward/back', self.old.parent / 'elsewhere')
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, 'Named saves/far/three.sav': 'three', 'Named saves/near/three.sav': 'three',
                                                'Named saves/far/on/four.sav': 'four', 'Named saves/near/on/four.sav': 'four'})

    def test_a_second_one_waits_and_finds_it_done(self):
        real, second = carry_mod.finish, []
        def finish(*a):
            second.append(subprocess.Popen([sys.executable, carry_mod.__file__, '--from', self.old, '--to', self.new, '--done',
                                            os.fsencode(self.old).hex()], stderr=subprocess.PIPE, text=True))
            time.sleep(1)
            self.assertIsNone(second[0].poll())
            real(*a)
        carry_mod.finish = finish
        try:
            self.assertEqual(self.carry(self.old, self.new), 0)
        finally:
            carry_mod.finish = real
        self.assertIn('0 files', second[0].communicate(timeout=30)[1])
        self.assertEqual((second[0].returncode, self.files(self.new)), (0, MINE))

    def test_folders_whose_names_end_as_files_left_out_do(self):
        more = {'Named saves/before the fight.lock/a.sav': 'a', 'Journal/old.tmp/b.json': 'b', 'areas/sl/my/isle.json': 'isle',
                'areas/wotr/Older version - isle.json.kept': 'older'}
        put(self.old, more)
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, **more})

    @unittest.skipIf(os.name == 'nt', 'Windows has no paths that long')
    def test_names_as_long_as_a_drive_takes(self):
        long = {f'Named saves/{"n" * 251}.sav': 'one', f'Named saves/{"д" * 125}.sav': 'two', f'Journal/a.{"e" * 250}': 'three'}
        put(self.old, long)
        put(self.new, {name: 'another' for name in long})
        self.assertEqual(self.carry(self.old, self.new), 0)
        got = self.files(self.new)
        self.assertEqual(sorted(got.values()), sorted([*MINE.values(), *long.values(), *['another'] * 3]))
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), got)

    def test_a_folder_that_links_in_both_lead_to(self):
        """The same one: what is there is there. One of the old one's under another name in the new one: no copy into itself."""
        for at, code in (('Named saves', 0), ('Named saves/b', 6)):
            old, new = self.folders()
            far = old.parent / 'far'
            put(far, {'a.sav': 'a', 'copied-from.json': '{}', 'Page 1 slot 01 - x.SAV': 'x'})
            shutil.rmtree(old / 'Named saves')
            (old / at).parent.mkdir(exist_ok=True)
            lead(old / at, far)
            lead(new / 'Named saves', far)
            for _ in range(2):
                self.assertEqual(self.carry(old, new), code)
                self.assertEqual(self.files(far), {'a.sav': 'a', 'copied-from.json': '{}', 'Page 1 slot 01 - x.SAV': 'x'})

    def test_an_old_folder_that_is_gone_is_not_a_copy_done(self):
        shutil.rmtree(self.old)
        self.assertEqual(self.carry(self.old, self.new), 5)
        self.assertEqual(self.files(self.new), {})
        self.assertFalse(self.noted(self.old, self.new))


if __name__ == '__main__':
    if sys.argv[1:2] == [STOP]:
        CarryMod().stop(*map(Path, sys.argv[2:4]), int(sys.argv[4]))
        sys.exit()
    unittest.main()
