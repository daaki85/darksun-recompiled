"""The player's files carried from an older Obsidian Edition (tools/carry_mod.py), stopped or met by another
program at every line it runs: what is anybody else's stays, and the next copy ends as a whole one."""
import contextlib
import io
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import carry_mod  # noqa: E402

MINE = {'settings.json': '{"mine": 1}', 'Named saves/a/SAVE01.SAV': 'one ' * 9, 'Named saves (Wake of the Ravager)/b/SAVE02.SAV': 'two ' * 9}
SAVE = 'Named saves/a/SAVE01.SAV'
STOP = '--stop'                                 # (this file as a program: a copy to end, where there is no fork)
CODE = {carry_mod.__file__, shutil.__file__}


class At:
    """Runs DO just before the line numbered N of the copy's code (and of shutil's under it), counted as they run."""
    def __init__(self, n, do):
        self.n, self.do, self.lines = n, do, 0

    def __call__(self, frame, event, arg):
        if frame.f_code.co_filename not in CODE:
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


def put(root, files):
    for name, text in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text)


class CarryMod(unittest.TestCase):
    def setUp(self):
        self.old, self.new = self.folders()

    def folders(self, saves_in=None):
        """The two mods' folders, the new one's Named saves in the folder SAVES_IN of another drive if given."""
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        old, new = Path(tmp.name).resolve() / 'old', Path(tmp.name).resolve() / 'new'
        put(old, MINE)
        put(new, {'SOURCE.txt': 'ours'})
        if saves_in:
            there = tempfile.TemporaryDirectory(dir=saves_in)
            self.addCleanup(there.cleanup)
            (new / 'Named saves').symlink_to(there.name)
        return old, new

    def carry(self, old, new, at=None):
        with contextlib.redirect_stderr(io.StringIO()), at or contextlib.nullcontext():
            return carry_mod.main(['--from', str(old), '--to', str(new), '--done', os.fsencode(old).hex()])

    def files(self, new):
        """What NEW has but its own SOURCE.txt and the copy's note."""
        return {os.path.relpath(os.path.join(folder, name), new).replace(os.sep, '/'): Path(folder, name).read_text()
                for folder, _, names in os.walk(new, followlinks=True) for name in names if name not in ('SOURCE.txt', carry_mod.NOTE)}

    def lines(self, fails=False):
        """How many lines a copy runs, one that FAILS at its end or a good one."""
        old, new = self.folders()
        with self.failing(fails):
            at = At(0, None)
            self.carry(old, new, at)
        self.assertGreater(at.lines, 50)
        return at.lines

    @contextlib.contextmanager
    def failing(self, fails=True):
        """The note that a copy is done can't be written, so all of it is taken back."""
        real = carry_mod.finish
        def full(*a):
            raise OSError('the disk is full')
        carry_mod.finish = full if fails else real
        try:
            yield
        finally:
            carry_mod.finish = real

    def test_a_save_written_there_meanwhile_is_never_written_over_or_taken_away(self):
        """#409, at every line of a copy that ends well and of one that is taken back."""
        for fails in (False, True):
            for n in range(1, self.lines(fails) + 1):
                old, new = self.folders()
                def write():
                    put(new, {'Named saves/a/mine.tmp': 'played here'})
                    os.replace(new / 'Named saves/a/mine.tmp', new / SAVE)
                with self.failing(fails):
                    code = self.carry(old, new, At(n, write))
                self.assertEqual(code, int(fails), n)
                self.assertEqual(self.files(new), {**({} if fails else MINE), SAVE: 'played here'}, (n, fails))

    def stopped(self, old, new, n, fails):
        """The copy in a process of its own, ended there and then at its N-th line; False if it had fewer."""
        if not hasattr(os, 'fork'):
            return subprocess.run([sys.executable, __file__, STOP, old, new, str(n), str(int(fails))]).returncode == 9
        pid = os.fork()
        if not pid:
            try:
                self.stop(old, new, n, fails)
            finally:
                os._exit(0)
        return os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]) == 9

    def stop(self, old, new, n, fails):
        with self.failing(fails):
            self.carry(old, new, At(n, lambda: os._exit(9)))

    def test_a_copy_stopped_at_any_line_leaves_whole_files_and_the_next_one_is_complete(self):
        """#410, and #395 with it: the program ended there and then, its Named saves on the same drive and on another;
        and in a copy that fails at its end, so as it is taken back."""
        drives = [None] + ['/dev/shm'] * (os.path.isdir('/dev/shm') and os.stat('/dev/shm').st_dev != os.stat(tempfile.gettempdir()).st_dev)
        for drive, fails in [(drive, False) for drive in drives] + [(None, True)]:
            for n in range(1, 100000):
                old, new = self.folders(drive)
                stopped = self.stopped(old, new, n, fails)
                for name, text in self.files(new).items():
                    if name in MINE:
                        self.assertEqual(text, MINE[name], (drive, n))
                if not stopped:
                    break
                done = (new / carry_mod.NOTE).exists() and (new / carry_mod.NOTE).read_bytes() == os.fsencode(old) + b'\n'
                later = MINE if done else {**MINE, 'settings.json': '{"mine": 2}', SAVE: 'played on'}
                put(old, {**MINE, 'settings.json': '{"mine": 2}', SAVE: 'played on'})
                self.assertEqual(self.carry(old, new), 0)
                self.assertEqual(self.files(new), later, (drive, n))
            self.assertGreater(n, 50)
    def test_the_old_folder_s_files_change_meanwhile(self):
        """The older one is running: what is copied is whole and of one moment, its last if it came in time."""
        now = {**MINE, 'settings.json': '{"mine": 2}', SAVE: 'played on'}
        def write():
            for name in ('settings.json', SAVE):
                put(old, {'other.tmp': now[name]})
                os.replace(old / 'other.tmp', old / name)
        early = 0
        for n in range(1, self.lines() + 1):
            old, new = self.folders()
            self.assertEqual(self.carry(old, new, At(n, write)), 0)
            got = self.files(new)
            self.assertIn(got, (MINE, now), n)
            early += got == now
        self.assertGreater(early, 50)

    def test_saves_to_put_back_turn_up_meanwhile(self):
        for n in range(1, self.lines() + 1):
            old, new = self.folders()
            code = self.carry(old, new, At(n, lambda: put(old, {carry_mod.PENDING: '{}'})))
            self.assertEqual((code, self.files(new)), (0, MINE) if not code else (carry_mod.WAITS, {}), n)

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

    def test_a_list_left_by_a_copy_that_was_done_takes_nothing_back(self):
        """The program ended between the note and the list's removal; then the files of another older folder are copied."""
        def left(at):
            if not at.endswith(carry_mod.LIST):
                real(at)
        real, carry_mod.remove = carry_mod.remove, left
        try:
            self.assertEqual(self.carry(self.old, self.new), 0)
        finally:
            carry_mod.remove = real
        self.assertTrue((self.new / carry_mod.LIST).exists())
        other = self.old.parent / 'other'
        put(other, {'settings.json': '{"mine": 0}', 'Journal/one.json': 'j'})
        self.assertEqual(self.carry(other, self.new), 0)
        self.assertEqual(self.files(self.new), {**MINE, 'Journal/one.json': 'j'})
        self.assertEqual((self.new / carry_mod.NOTE).read_bytes(), os.fsencode(self.old) + b'\n' + os.fsencode(other) + b'\n')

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

    def test_an_old_folder_that_is_gone_is_not_a_copy_done(self):
        shutil.rmtree(self.old)
        self.assertEqual(self.carry(self.old, self.new), 1)
        self.assertEqual(self.files(self.new), {})
        self.assertFalse((self.new / carry_mod.NOTE).exists())


if __name__ == '__main__':
    if sys.argv[1:2] == [STOP]:
        CarryMod().stop(*sys.argv[2:4], *map(int, sys.argv[4:]))
        sys.exit()
    unittest.main()
