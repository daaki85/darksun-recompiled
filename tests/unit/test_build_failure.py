"""tools/build_game.py says why a build stopped, whatever stopped it. The program shows the player the
line that begins "The build stopped: " (runtime/build.c's consume); only a BuildError had one, so a second
start while a build ran, a full disk, a folder that can't be written and a path with an accent in a failed
tool's words all came up as "The builder stopped before the game was made. Its window, or its log, says
why", with a log that did not say. No game files: the translating tools are stand-ins (test_build_stop.py)."""
import errno
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

try:
    import fcntl
except ImportError:             # (Windows: the command-line half is skipped)
    fcntl = None

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import build_game  # noqa: E402

SIZES = {'ds1': 611408, 'ds2': 634416}
LIFT = "import sys, pathlib\np = pathlib.Path(sys.argv[1]) / 'gen'\np.mkdir()\n(p / 'recomp_000.c').write_text('int test;')\n"
CC = '#!/bin/sh\nwhile [ $# -gt 0 ]; do [ "$1" = -o ] && { echo made > "$2"; exit 0; }; shift; done\n'


@unittest.skipUnless(fcntl, 'a POSIX system')
class Failure(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildfail-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.tools = self.root / 'tools'
        self.tools.mkdir()
        for name in ('build_game.py', 'build_compiler.py', 'build_progress.py'):
            shutil.copy(REPO / 'tools' / name, self.tools)
        for name in ('build_image', 'find_funcs', 'lift_drivers', 'game_strings'):
            (self.tools / f'{name}.py').touch()
        (self.tools / 'lift.py').write_text(LIFT)
        (self.root / 'runtime').mkdir()
        (self.root / 'runtime' / 'module_stubs.c').write_text('int stub;')
        self.cc = self.root / 'cc'
        self.cc.write_text(CC)
        self.cc.chmod(0o755)

    def game(self, name='game'):
        folder = self.root / name
        folder.mkdir(exist_ok=True)
        (folder / 'RESOURCE.GFF').touch()
        return folder

    def build(self, tag, game=None, out=None, **env):
        game = game or self.game()
        (game / 'DSUN.EXE').write_bytes(bytes(SIZES[tag]))
        self.out = out or self.root / 'build' / tag
        p = subprocess.run([sys.executable, str(self.tools / 'build_game.py'), tag, '--game', str(game), '--out',
                            str(self.out), '--cc', str(self.cc), '--progress-pipe'],
                           env=dict(os.environ, **env), capture_output=True, timeout=60)
        text = p.stdout.decode('utf-8', 'surrogateescape')
        said = [line[len('The build stopped: '):] for line in text.splitlines() if line.startswith('The build stopped: ')]
        return p, said

    def test_a_build_that_works(self):
        for tag in SIZES:
            p, said = self.build(tag)
            self.assertEqual((p.returncode, said), (0, []), p.stderr)

    def test_a_tool_may_print_a_letter_the_system_has_no_place_for(self):
        # (Windows' encoding for a Western system, and a translation's line or a folder's name in Russian)
        (self.tools / 'find_funcs.py').write_text(r"print('line 5 (\u0418\u0433\u0440\u0430): not in the game')")
        for tag in SIZES:
            p, said = self.build(tag, PYTHONIOENCODING='cp1252', PYTHONUTF8='0')
            self.assertEqual((p.returncode, said), (0, []))
            self.assertIn('\u0418\u0433\u0440\u0430', (self.out / 'build.log').read_text(encoding='utf-8'))

    def test_a_second_start_says_the_first_is_still_building(self):
        for tag in SIZES:
            out = self.root / 'build' / tag
            out.mkdir(parents=True)
            (out / 'build.log').write_text("the first build's log\n")
            with open(out / 'build.lock', 'a+b') as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                p, said = self.build(tag)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(len(said), 1, p.stdout)
            self.assertIn('still being made', said[0])
            self.assertEqual((out / 'build.log').read_text(), "the first build's log\n")

    def test_a_full_disk_is_said(self):
        # (/dev/full: every write to it fails as on a full disk)
        for tag in SIZES:
            (self.tools / 'build_image.py').write_text("open('/dev/full', 'w').write('x' * 100000)\n")
            p, said = self.build(tag)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(len(said), 1, p.stderr)
            self.assertIn('disk is full', said[0])
            self.assertNotIn('Traceback', said[0])

    def test_a_full_disk_for_the_log_itself_is_said(self):
        for tag in SIZES:
            out = self.root / 'build' / tag
            out.mkdir(parents=True)
            (out / 'build.log').symlink_to('/dev/full')
            (self.tools / 'build_image.py').write_text("open('/dev/full', 'w').write('x' * 100000)\n")
            p, said = self.build(tag)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(len(said), 1, p.stderr)
            self.assertIn('disk is full', said[0])

    def test_a_folder_that_cannot_be_made_is_said(self):
        (self.root / 'build').write_text('a file where the folder goes')
        for tag in SIZES:
            p, said = self.build(tag)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(len(said), 1, p.stderr)
            self.assertIn(str(self.root / 'build'), said[0])

    def built(self):
        return {f: (self.out / f).read_bytes() for f in ('built-from.txt', 'image.bin', 'layout.json', 'misses.txt', 'game.so')}

    def test_a_rebuild_that_stops_leaves_the_build_that_was_there(self):
        image = ("import pathlib, sys, time\nout = pathlib.Path(sys.argv[3])\n"
                 "(out / 'image.bin').write_text(str(time.time_ns()))\n(out / 'layout.json').write_text('{\"layout_format\": 2}')\n")
        fails = {'a failed step': 'raise SystemExit("no")\n',
                 'the builder killed': 'import os\nos.kill(os.getppid(), 9)\n'}
        for tag in SIZES:
            (self.tools / 'build_image.py').write_text(image)
            (self.tools / 'lift.py').write_text(LIFT)
            self.build(tag)
            (self.out / 'misses.txt').write_text('12345\n')              # (a run found a routine)
            before = self.built()
            for name, step in fails.items():
                (self.tools / 'build_image.py').write_text(image + "(out / 'misses.txt').write_text('')\n")
                (self.tools / 'lift.py').write_text(step)
                p, _ = self.build(tag)
                self.assertNotEqual(p.returncode, 0)
                if name == 'the builder killed':                         # (the next build finds it, and stops too)
                    (self.tools / 'lift.py').write_text(fails['a failed step'])
                    self.build(tag)
                self.assertEqual(self.built(), before, (tag, name))
                self.assertFalse((self.out / 'kept').exists())
            (self.tools / 'build_image.py').write_text(image)
            (self.tools / 'lift.py').write_text(LIFT)
            self.assertEqual(self.build(tag)[0].returncode, 0)           # (and one that works takes its place)
            self.assertNotEqual(self.built()['image.bin'], before['image.bin'])
            self.assertFalse((self.out / 'kept').exists())

    def test_an_accent_in_a_failed_tool_s_words(self):
        # (LC_ALL=C with Python's own UTF-8 turned off stands for Windows: a log in an encoding that
        # can't hold every character)
        plain = dict(LC_ALL='C', PYTHONCOERCECLOCALE='0', PYTHONUTF8='0')
        (self.tools / 'build_image.py').write_text("import sys\nsys.exit('no such place: ' + sys.argv[1])\n")
        for tag in SIZES:
            p, said = self.build(tag, self.game('Jeux de José'), **plain)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(len(said), 1, p.stderr)
            self.assertIn('build_image.py stopped', said[0])
            self.assertIn('no such place', (self.out / 'build.log').read_text(encoding='utf-8'))


class Reason(unittest.TestCase):
    def reason(self, e):
        return build_game.stop_reason(e, tempfile.gettempdir())

    def test_the_disk_in_each_system_s_words(self):
        for e in (OSError(errno.ENOSPC, os.strerror(errno.ENOSPC)),
                  build_game.BuildError("ld: final link failed: No space left on device"),
                  build_game.BuildError("OSError: [WinError 112] There is not enough space on the disk")):
            self.assertIn('disk is full', self.reason(e))
        with mock.patch.object(build_game.shutil, 'disk_usage', return_value=mock.Mock(free=1 << 20)):
            self.assertIn('disk is full', self.reason(build_game.BuildError("tcc: could not write 'game.so.new'")))

    def test_a_file_in_use_or_read_only_is_named(self):
        self.assertIn('/x/game.dll', self.reason(PermissionError(13, 'Permission denied', '/x/game.dll')))

    def test_a_read_only_disk_is_said(self):
        # (an AppImage started without unpacking it: "Read-only file system" with a mount's name was all)
        self.assertIn('unpacked first', self.reason(OSError(errno.EROFS, os.strerror(errno.EROFS), '/tmp/.mount_dark/build')))

    def test_anything_else_keeps_its_own_words(self):
        self.assertEqual(self.reason(build_game.BuildError('no RESOURCE.GFF')), 'no RESOURCE.GFF')
        self.assertIn("KeyError: 'tsr'", self.reason(KeyError('tsr')))


if __name__ == '__main__':
    unittest.main()
