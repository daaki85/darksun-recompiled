"""The player's files carried from an older Obsidian Edition: the rules A to F at the top of tools/carry_mod.py, held
with the copy stopped, or met by another program, at every line it runs."""
import contextlib
import io
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import carry_mod  # noqa: E402

SAVE = 'Named saves/one.sav'
MINE = {'settings.json': '{"mine": 1}', SAVE: 'original game', 'Named saves (Wake of the Ravager)/b/two.sav': 'two ' * 9}
LATER = {**MINE, 'settings.json': '{"mine": 2}', SAVE: 'played on'}
OLDER = 'Named saves/Older version - one.sav'
STOP = '--stop'                                 # (this file as a program: a copy to end, where there is no fork)
OWN = re.compile(r'.+\.[0-9a-f]{12}(\.part)?\.tmp|carrying-over(-ready)?\.json|carried-over\.txt')
MEMORY = '/dev/shm' if os.path.isdir('/dev/shm') else None    # (hundreds of copies, each flushed to the disk: a drive that is quick)
carry_mod.TRIES, carry_mod.PAUSE = 2, 0.001


class At:
    """Runs DO just before the line numbered N of the copy's code, counted as they run."""
    def __init__(self, n, do):
        self.n, self.do, self.lines = n, do, 0

    def __call__(self, frame, event, arg):
        if frame.f_code.co_filename != carry_mod.__file__:
            return None
        if event == 'line':
            self.lines += 1
            if self.n and self.lines >= self.n:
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
        if not cls.roots or name not in cls.CALLS:
            return
        f = sys._getframe(1)
        while f and f.f_code.co_filename not in (__file__, carry_mod.__file__):
            f = f.f_back
        if not f or f.f_code.co_filename == __file__:    # (the other program's doing)
            return
        def ours(at):
            at = os.path.abspath(os.fsdecode(at))
            return at.startswith(str(cls.roots[1]) + os.sep) and OWN.fullmatch(os.path.basename(at))
        if name == 'open' and isinstance(args[0], (str, bytes)) and args[2] & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND):
            cls.wrong += [] if ours(args[0]) else [(name, args)]
        elif name == 'os.mkdir':
            cls.wrong += [] if (str(args[0]) + os.sep).startswith(str(cls.roots[1]) + os.sep) else [(name, args)]
        elif name != 'open':                  # (what a rename or a link makes is put()'s, never over another)
            cls.wrong += [] if ours(args[0]) else [(name, args)]


sys.addaudithook(Watch.event)


def put(root, files):
    for name, text in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text)


def replace(root, files):
    """FILES written as a careful program does: whole, then in one step."""
    for name, text in files.items():
        put(root, {name + '.other.tmp': text})
        os.replace(root / (name + '.other.tmp'), root / name)


class CarryMod(unittest.TestCase):
    def setUp(self):
        self.old, self.new = self.folders()

    def folders(self, saves_in=None):
        """The two mods' folders, the new one's Named saves in the folder SAVES_IN of another drive if given."""
        tmp = tempfile.TemporaryDirectory(dir=MEMORY)
        self.addCleanup(tmp.cleanup)
        old, new = Path(tmp.name).resolve() / 'old', Path(tmp.name).resolve() / 'new'
        put(old, MINE)
        new.mkdir()
        if saves_in:
            there = tempfile.TemporaryDirectory(dir=saves_in)
            self.addCleanup(there.cleanup)
            (new / 'Named saves').symlink_to(there.name)
        return old, new

    def carry(self, old, new, at=None):
        """One run; its exit code. A None OLD: what is left of an earlier one."""
        which = ['--from', str(old), '--done', os.fsencode(old).hex()] if old else []
        Watch.roots, Watch.wrong = [old, new], []
        try:
            with contextlib.redirect_stderr(io.StringIO()), at or contextlib.nullcontext():
                return carry_mod.main(['--to', str(new), *which])
        finally:
            Watch.roots = None
            self.assertEqual(Watch.wrong, [])

    def files(self, new):
        """What NEW has but the copy's note."""
        return {os.path.relpath(os.path.join(folder, name), new).replace(os.sep, '/'): Path(folder, name).read_text()
                for folder, _, names in os.walk(new, followlinks=True) for name in names if name != carry_mod.NOTE and Path(folder, name).exists()}

    def noted(self, old, new):
        return os.fsencode(old) in (new / carry_mod.NOTE).read_bytes().split(b'\n')[:-1] if (new / carry_mod.NOTE).exists() else False

    @contextlib.contextmanager
    def failing(self, fails=True):
        """The note that a copy is done can't be written."""
        real = carry_mod.finish
        def full(*a):
            raise OSError('the disk is full')
        carry_mod.finish = full if fails else real
        try:
            yield
        finally:
            carry_mod.finish = real

    def lines(self):
        """How many lines a copy runs."""
        at = At(0, None)
        self.assertEqual(self.carry(*self.folders(), at), 0)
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
        for n in range(1, 100000):
            old, new = self.folders(drive)
            if not self.stopped(old, new, n):
                self.assertGreater(n, 50)
                return
            for name, text in self.files(new).items():
                if name in MINE:
                    self.assertEqual(text, MINE[name], n)
            yield n, old, new, self.noted(old, new) or (new / carry_mod.READY).exists()

    # ---- another program writes in the new folder
    def test_a_save_written_there_meanwhile_stays(self):
        """#409, at every line; its bytes the same as the copy's, or not."""
        for text in ('played here', MINE[SAVE]):
            for n in range(1, self.lines() + 1):
                old, new = self.folders()
                before = []
                def write():
                    before.append((new / SAVE).exists())
                    replace(new, {SAVE: text})
                self.assertEqual(self.carry(old, new, At(n, write)), 0, n)
                beside = {} if before[0] or text == MINE[SAVE] else {OLDER: MINE[SAVE]}    # (the copy's own: rule E)
                self.assertEqual(self.files(new), {**MINE, SAVE: text, **beside}, n)

    def test_a_save_written_there_after_a_stop_stays(self):
        """#414: also one with the very bytes the copy had for it, and the old one played on since."""
        for text in ('played here', MINE[SAVE]):
            for n, old, new, decided in self.every_stop():
                copied = MINE if decided else LATER
                in_place = (new / SAVE).exists() and not list(new.glob(SAVE + '.*.tmp'))
                beside = {} if in_place or text == copied[SAVE] else {OLDER: copied[SAVE]}
                replace(new, {SAVE: text})
                replace(old, LATER)
                self.assertEqual(self.carry(old, new), 0)
                self.assertEqual(self.files(new), {**copied, SAVE: text, **beside}, n)

    def test_two_saves_written_there_as_the_copy_fails(self):
        """#415: the first is moved away by its own program, and another written under the name."""
        with self.failing():
            total = At(0, None)
            self.carry(*self.folders(), total)
            for n in range(1, total.lines + 1):
                old, new = self.folders()
                def write():
                    replace(new, {SAVE: 'save A'})
                    os.rename(new / SAVE, new / 'Named saves/moved.sav')
                    replace(new, {SAVE: 'save B'})
                self.assertEqual(self.carry(old, new, At(n, write)), carry_mod.Unfinished.code, n)
                got = self.files(new)
                self.assertEqual((got[SAVE], got['Named saves/moved.sav']), ('save B', 'save A'), n)

    def test_one_whose_name_and_the_next_are_taken(self):
        """Rule E, with the old folder gone by the time the copy goes on."""
        for n, old, new, decided in self.every_stop():
            if not decided or self.files(new).get(SAVE):
                continue
            replace(new, {SAVE: 'played here', OLDER: 'mine too'})
            shutil.rmtree(old)
            self.assertEqual(self.carry(None, new), 0)
            self.assertEqual(self.files(new), {**MINE, SAVE: 'played here', OLDER: 'mine too',
                                               'Named saves/Older version 2 - one.sav': MINE[SAVE]}, n)

    def test_one_of_its_own_files_taken_away(self):
        """A cleaning program's doing, between two runs: that one is copied afresh."""
        for n, old, new, decided in self.every_stop():
            for gone in new.glob('Named saves/*.tmp'):
                gone.unlink()
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new), MINE, n)

    def test_a_save_there_from_the_start_is_kept_beside_the_copy(self):
        """Rule E: the player may delete the old folder once all is noted as copied. A map is left out: the mods bring theirs."""
        put(self.old, {'areas/sl/isle.json': 'the old release\'s', 'areas/sl/mine.json': 'm'})
        put(self.new, {SAVE: 'played here', 'settings.json': MINE['settings.json'], 'areas/sl/isle.json': 'the new release\'s'})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, SAVE: 'played here', OLDER: MINE[SAVE], 'areas/sl/isle.json': 'the new release\'s',
                                                'areas/sl/mine.json': 'm'})

    def test_the_loader_does_not_take_it_for_its_own_copy_of_a_slot(self):
        """It removes a second copy of a slot (the mod's dsloader/namedsaves.py, COPY and sync)."""
        name = 'Page 1 slot 01 - Tyr.SAV'
        put(self.old, {'Named saves/' + name: 'old'})
        put(self.new, {'Named saves/' + name: 'new'})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual([n for n in os.listdir(self.new / 'Named saves') if re.match(r'(?i)^Page \d+ slot \d+ - .*\.SAV$', n)], [name])
        self.assertEqual((self.new / 'Named saves' / f'Older version - {name}').read_text(), 'old')

    # ---- the copy stops
    def test_stopped_at_any_line_the_next_run_completes_it(self):
        """#395, #410: on the same drive and with the Named saves on another."""
        there = tempfile.gettempdir()
        for drive in [None] + [there] * bool(MEMORY and os.stat(MEMORY).st_dev != os.stat(there).st_dev):
            for n, old, new, decided in self.every_stop(drive):
                if not decided:
                    self.assertFalse(set(self.files(new)) & set(MINE), n)
                replace(old, LATER)
                self.assertEqual(self.carry(old, new), 0)
                self.assertEqual(self.files(new), MINE if decided else LATER, (drive, n))

    def test_once_decided_it_goes_on_without_the_old_folder(self):
        for n, old, new, decided in self.every_stop():
            shutil.rmtree(old)
            self.assertEqual(self.carry(None, new), 0)
            if decided:
                self.assertEqual(self.files(new), MINE, n)
                self.assertTrue(self.noted(old, new))
            else:
                self.assertFalse(set(self.files(new)) & set(MINE) or self.noted(old, new), n)

    def test_the_drive_of_the_saves_is_off_as_it_goes_on(self):
        """Neither noted nor forgotten, though the old folder is gone: the drive's folder missing, or an empty one in its
        place. Once it is back all is well."""
        for empty in (False, True):
            for n, old, new, decided in self.every_stop(MEMORY or tempfile.gettempdir()):
                if not decided or self.noted(old, new):
                    continue
                shutil.rmtree(old)
                drive = (new / 'Named saves').resolve()
                os.rename(drive, f'{drive}-off')
                if empty:
                    drive.mkdir()
                self.assertEqual(self.carry(None, new), 5 , n)
                self.assertFalse(self.noted(old, new))
                self.assertEqual({k: v for k, v in self.files(new).items() if k in MINE}, {k: v for k, v in MINE.items() if k != SAVE}, n)
                if empty:
                    for left in drive.iterdir():
                        self.fail(f'{n}: {left}')
                    drive.rmdir()
                os.rename(f'{drive}-off', drive)
                self.assertEqual(self.carry(None, new), 0)
                self.assertEqual(self.files(new), MINE, n)
                self.assertTrue(self.noted(old, new))

    def test_a_damaged_list_of_a_copy_that_is_decided(self):
        """The old folder is gone too: the files' own names say whose they are."""
        for n, old, new, decided in self.every_stop():
            if not decided or self.noted(old, new):
                continue
            ready = new / carry_mod.READY
            ready.write_bytes(ready.read_bytes()[:n % 3 * 40])
            shutil.rmtree(old)
            self.assertEqual(self.carry(None, new), 0)
            self.assertEqual(self.files(new), MINE, n)

    def test_a_damaged_list_and_the_drive_of_the_saves_off(self):
        for n, old, new, decided in self.every_stop(MEMORY or tempfile.gettempdir()):
            if not decided or self.noted(old, new):
                continue
            (new / carry_mod.READY).write_text('')
            shutil.rmtree(old)
            drive = (new / 'Named saves').resolve()
            os.rename(drive, f'{drive}-off')
            self.assertEqual(self.carry(None, new), 5, n)
            os.rename(f'{drive}-off', drive)
            self.assertEqual(self.carry(None, new), 0)
            self.assertEqual(self.files(new), MINE, n)

    def test_a_save_the_player_removed_before_it_goes_on(self):
        """It stays removed if the old folder is gone too, and is no reason to stop at every start."""
        for n, old, new, decided in self.every_stop():
            if not decided or self.noted(old, new) or not (new / SAVE).exists():
                continue
            for at in new.glob('Named saves/one.sav*'):
                at.unlink()
            shutil.rmtree(old)
            self.assertEqual(self.carry(None, new), 0)
            self.assertEqual(self.files(new), {name: text for name, text in MINE.items() if name != SAVE}, n)
            self.assertTrue(self.noted(old, new))

    def test_an_error_after_it_is_decided_puts_off_the_rest(self):
        with self.failing():
            self.assertEqual(self.carry(self.old, self.new), 5)
        self.assertFalse(self.noted(self.old, self.new))
        self.assertEqual(self.carry(None, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    def test_a_line_cut_off_in_the_note_is_none(self):
        """#417: a cut off line, whatever it has, is not made whole by the next copy's."""
        other = self.old.parent / 'other'
        for cut in (os.fsencode(self.old), os.fsencode(self.old)[:-1], b'x'):
            for before in (b'', b'/some/where\n'):
                old, new = self.folders()
                put(other, {'Journal/one.json': 'j'})
                (new / carry_mod.NOTE).write_bytes(before + cut)
                self.assertEqual(self.carry(other, new), 0)
                self.assertEqual((new / carry_mod.NOTE).read_bytes(), before + os.fsencode(other) + b'\n')
                self.assertEqual(self.carry(self.old, new), 0)
                self.assertEqual(self.files(new), {**MINE, 'Journal/one.json': 'j'})

    # ---- another program writes in the old folder
    def test_a_save_half_written_in_the_old_one_is_not_copied(self):
        """#416: its writer pauses with the file open; then it is whole."""
        for n in range(self.lines()):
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
            self.assertEqual(set(self.files(new)) & set(MINE), set() if code else set(MINE), n)
            if not code:                      # (it was decided before the writer came, with what was there then)
                self.assertEqual(self.files(new)[SAVE], MINE[SAVE], n)
            writer[0].write('ginal game')
            writer[0].close()
            self.assertEqual(self.carry(old, new), 0)
            self.assertEqual(self.files(new), MINE, n)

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
            self.assertIn(self.files(new)[SAVE], (a, b), n)

    def test_the_old_folder_s_files_are_of_one_moment(self):
        """The older one is running: its last, if it came in time."""
        early = 0
        for n in range(1, self.lines() + 1):
            old, new = self.folders()
            self.assertEqual(self.carry(old, new, At(n, lambda: replace(old, LATER))), 0)
            got = self.files(new)
            self.assertIn(got, (MINE, LATER), n)
            early += got == LATER
        self.assertGreater(early, 50)

    def test_the_old_one_is_playing(self):
        """Its Loader holds the lock on its game: game.lock beside settings.json (the mod's dsloader/launch.py, GAME_LOCK)."""
        put(self.old, {'game.lock': '1 the Loader\n'})
        with open(self.old / 'game.lock', 'r+b') as f:
            carry_mod.lock(f.fileno())
            self.assertEqual(self.carry(self.old, self.new), 4)
        self.assertEqual(self.files(self.new), {})
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), MINE)

    def test_saves_to_put_back_turn_up_meanwhile(self):
        """#396"""
        for n in range(1, self.lines() + 1):
            old, new = self.folders()
            code = self.carry(old, new, At(n, lambda: put(old, {carry_mod.PENDING: '{}'})))
            self.assertEqual((code, self.files(new)), (0, MINE) if not code else (3, {}), n)

    # ---- the rest
    def test_a_drive_without_links(self):
        """A memory card's: the file is still put there whole, and never over another's."""
        def none(*a):
            raise PermissionError(1, 'no links here')
        real, carry_mod.os.link = os.link, none
        try:
            self.assertEqual(self.carry(self.old, self.new), 0)
            self.assertEqual(self.files(self.new), MINE)
            put(self.new, {'a': 'mine', 'b': 'theirs'})
            with self.assertRaises(FileExistsError):
                carry_mod.put(str(self.new / 'a'), str(self.new / 'b'))
        finally:
            carry_mod.os.link = real
        self.assertEqual((self.new / 'b').read_text(), 'theirs')

    @unittest.skipIf(os.name == 'nt', 'links are for administrators there')
    def test_folders_that_are_links(self):
        """Their saves are copied too, and one that leads back up is not walked for ever."""
        put(self.old.parent, {'elsewhere/three.sav': 'three'})
        (self.old / 'Named saves/far').symlink_to(self.old.parent / 'elsewhere')
        (self.old / 'Named saves/near').symlink_to(self.old.parent / 'elsewhere')
        (self.old / 'Named saves/ring').symlink_to(self.old / 'Named saves')
        self.assertEqual(self.carry(self.old, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, 'Named saves/far/three.sav': 'three', 'Named saves/near/three.sav': 'three'})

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

    def test_a_name_the_new_folder_cannot_take(self):
        """Found out before the copy is decided, or neither version could start again."""
        put(self.old, {'Named saves/' + 'n' * 250: 'long'})
        self.assertEqual(self.carry(self.old, self.new), 1)
        self.assertEqual(self.files(self.new), {})

    def test_an_old_folder_that_is_gone_is_not_a_copy_done(self):
        shutil.rmtree(self.old)
        self.assertEqual(self.carry(self.old, self.new), 1)
        self.assertEqual(self.files(self.new), {})
        self.assertFalse(self.noted(self.old, self.new))


if __name__ == '__main__':
    if sys.argv[1:2] == [STOP]:
        CarryMod().stop(*map(Path, sys.argv[2:4]), int(sys.argv[4]))
        sys.exit()
    unittest.main()
