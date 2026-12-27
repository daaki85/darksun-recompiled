"""tools/build_game.py's command line with the real GCC, no game files (the game's files empty stand-ins, the
translating tools stand-ins that write one tiny C file): Codex's builder review (2026-12-15).
- #224, #225: a build stopped by Ctrl+C (SIGINT) or by kill's own signal (SIGTERM) ends every compiler it
  started, children and all (gcc killed alone left cc1 running), and progress.json says "failed" (after SIGTERM
  Python died at once: gcc and cc1 ran on and the file said "running"). GCC is held in its preprocessor on a
  FIFO header until the builder is stopped. POSIX only (Windows ends them with its job object).
- #240: the GCC driver killed on its own (the builder not signalled: the out-of-memory killer, say) is a failed
  compile, and its cc1 must not outlive the build.
- #252: the same at the final link: the driver killed while ld runs left collect2 and ld running (the link's
  cleanup killed the group only while the driver itself still ran). ld is held on a FIFO version script.
- #226: a compiler named by a path with a space in it ("Program Files") is one program.
- #229: the strings= stamp is the translation the build read, not the file as it is after the compile."""
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest
import zlib
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
GCC = shutil.which('gcc')
SIZES = {'ds1': 611408, 'ds2': 634416}           # (the stock DSUN.EXE's size names the game)
LIFT = """import sys, pathlib
p = pathlib.Path(sys.argv[1]) / 'gen'
p.mkdir()
(p / 'recomp_000.c').write_text('int test;')
"""


@unittest.skipUnless(GCC and os.name != 'nt', 'GCC on a POSIX system')
class BuilderCommandLine(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildstop-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        tools = self.root / 'tools'
        tools.mkdir()
        for name in ('build_game.py', 'build_compiler.py', 'build_progress.py'):
            shutil.copy(REPO / 'tools' / name, tools)
        for name in ('build_image', 'find_funcs', 'lift_drivers', 'game_strings'):
            (tools / f'{name}.py').touch()
        (tools / 'lift.py').write_text(LIFT)
        (self.root / 'runtime').mkdir()
        (self.root / 'runtime' / 'module_stubs.c').write_text('int stub;')
        (self.root / 'RESOURCE.GFF').touch()

    def start(self, tag, cc):
        (self.root / 'DSUN.EXE').write_bytes(bytes(SIZES[tag]))
        self.out = self.root / tag
        args = [sys.executable, str(self.root / 'tools' / 'build_game.py'), tag, '--game', str(self.root),
                '--out', str(self.out), '--cc', cc]
        env = dict(os.environ, DS_BUILD_JOBS='1')
        return subprocess.Popen(args, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                start_new_session=True)

    def state(self):
        return json.loads((self.out / 'progress.json').read_text())['state']

    def holding(self, fifo):
        """pids of the processes, not yet ended, whose command line names FIFO (gcc and cc1 reading it)"""
        rows = subprocess.check_output(['ps', '-wweo', 'pid=,stat=,args='], text=True)
        return [int(r.split(None, 2)[0]) for r in rows.splitlines()
                if str(fifo) in r and not r.split(None, 2)[1].startswith('Z') and 'ps -wweo' not in r]

    def stopped_build(self, tag, sig, driver_only=False):
        fifo = self.root / 'hold.h'
        if not fifo.exists():
            os.mkfifo(fifo)
        p = self.start(tag, f'{GCC} -include {fifo}')
        try:
            for _ in range(300):                                        # (until cc1 is reading the FIFO)
                rows = subprocess.check_output(['ps', '-wweo', 'args='], text=True)
                if any('cc1' in r and str(fifo) in r for r in rows.splitlines()):
                    break
                time.sleep(0.05)
            else:
                self.fail('cc1 never started')
            if driver_only:             # (to the gcc the builder started alone: under ccache, gcc runs gcc)
                rows = subprocess.check_output(['ps', '-wweo', 'pid=,ppid=,args='], text=True).splitlines()
                gcc = [int(r.split(None, 2)[0]) for r in rows if str(fifo) in r
                       and int(r.split(None, 2)[1]) == p.pid]
                self.assertEqual(len(gcc), 1, [r for r in rows if str(fifo) in r])
                os.kill(gcc[0], sig)
            else:
                p.send_signal(sig)                                      # (to the builder alone)
            code = p.wait(20)
            if not driver_only:                     # (a failed gcc may be followed by TinyCC: a build then)
                self.assertNotEqual(code, 0)
            time.sleep(0.3)
            left = self.holding(fifo)
            self.assertEqual(left, [], f'{tag}: compilers left running after {sig.name}'
                             + (' to the driver' if driver_only else ''))
            self.assertEqual(self.state(), ('failed' if code else 'done'))
        finally:
            for pid in self.holding(fifo):                               # (none, once fixed)
                try:
                    os.kill(pid, signal.SIGKILL)
                except OSError:
                    pass
            if p.poll() is None:
                p.kill()
            p.wait()

    def test_a_driver_killed_at_the_link_leaves_no_linker(self):
        fifo = self.root / 'wait.ver'
        os.mkfifo(fifo)
        for tag in SIZES:
            p = self.start(tag, f'{GCC} -Wl,--version-script={fifo}')
            try:
                for _ in range(600):                                    # (until ld is reading the FIFO)
                    rows = subprocess.check_output(['ps', '-wweo', 'comm=,args='], text=True)
                    if any(r.split(None, 1)[0] == 'ld' and str(fifo) in r for r in rows.splitlines()):
                        break
                    time.sleep(0.05)
                else:
                    self.fail('ld never started')
                rows = subprocess.check_output(['ps', '-wweo', 'pid=,ppid=,args='], text=True).splitlines()
                gcc = [int(r.split(None, 2)[0]) for r in rows if str(fifo) in r
                       and int(r.split(None, 2)[1]) == p.pid]
                self.assertEqual(len(gcc), 1, [r for r in rows if str(fifo) in r])
                os.kill(gcc[0], signal.SIGKILL)
                code = p.wait(60)                   # (a failed gcc may be followed by TinyCC: a build then)
                time.sleep(0.3)
                self.assertEqual(self.holding(fifo), [], f'{tag}: collect2 or ld left running after the link')
                self.assertEqual(self.state(), ('failed' if code else 'done'))
            finally:
                for pid in self.holding(fifo):                           # (none, once fixed)
                    try:
                        os.kill(pid, signal.SIGKILL)
                    except OSError:
                        pass
                if p.poll() is None:
                    p.kill()
                p.wait()

    def test_ctrl_c_ends_every_compiler(self):
        for tag in SIZES:
            self.stopped_build(tag, signal.SIGINT)

    def test_a_driver_killed_alone_leaves_no_cc1(self):
        for tag in SIZES:
            self.stopped_build(tag, signal.SIGKILL, driver_only=True)

    def test_sigterm_ends_every_compiler_and_says_failed(self):
        for tag in SIZES:
            self.stopped_build(tag, signal.SIGTERM)

    def test_a_compiler_path_with_a_space(self):
        folder = self.root / 'Program Files'
        folder.mkdir()
        (folder / 'gcc').symlink_to(GCC)
        for tag in SIZES:
            self.assertEqual(self.start(tag, str(folder / 'gcc')).wait(120), 0)
            self.assertEqual(self.state(), 'done')
        self.assertEqual(self.start('ds1', f'{GCC} -w').wait(120), 0)     # (a program and its options still split)

    def test_strings_stamp_is_the_text_the_build_read(self):
        translation = self.root / 'DSUN_STRINGS.TXT'
        (self.root / 'tools' / 'game_strings.py').write_text(
            "import sys, pathlib\n(pathlib.Path(sys.argv[1]) / 'used').write_bytes(pathlib.Path(sys.argv[2]).read_bytes())\n")
        # (the driver step, after the translation was read, saves a new version of it)
        (self.root / 'tools' / 'lift_drivers.py').write_text(
            f"open({str(translation)!r}, 'wb').write(b'# later version')\n")
        for tag in SIZES:
            translation.write_bytes(b'# first version')
            self.assertEqual(self.start(tag, GCC).wait(120), 0)
            used = (self.out / 'used').read_bytes()
            self.assertEqual(used, b'# first version')
            stamp = [line for line in (self.out / 'built-from.txt').read_text().splitlines()
                     if line.startswith('strings=')]
            self.assertEqual(stamp, [f'strings={len(used)} {zlib.crc32(used):08x}'], tag)


if __name__ == '__main__':
    unittest.main()
