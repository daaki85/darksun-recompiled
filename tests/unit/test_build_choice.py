"""Which build the program plays and when it makes one again (runtime/build.c), run on the real program with
no game in it (DS_METER_EXE, as test_build_meter.py), a stand-in builder that writes a tiny module, and
stand-in games of the right size. Each start is --build-only --headless: the builder's runs are counted."""
import contextlib
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
from build_game import CODE  # noqa: E402  (the number the program asks a build for: written by the stand-in builder too)
MOD = {'ds1o': ('ds1', 'DSUNLOG.EXE', 'DSCLOG.EXE'), 'ds2o': ('ds2', 'DSUNLOG2.EXE', 'DSCLOG2.EXE')}
PROGRAM = {'ds1': ('DSUN.EXE', 611408), 'ds2': ('DSUN.EXE', 634416), 'ct': ('CHARTRAN.EXE', 24761)}
MODULE = """#include "runtime.h"
#include "dsmodule.h"
static const DispEntry none[1];
static const GameDesc g = { .dispatch = none, .tag = TAG, .title = TAG, .exe = EXE, .exe_size = SIZE, .cd_sub = "", .build = TAG, .variant = VARIANT, .tsr_exe = "" };
const GameDesc *ds_module_init(const DsRuntimeApi *api) { (void)api; return &g; }
"""
BUILDER = """import pathlib, shutil, sys, zlib
arg = lambda name: pathlib.Path(sys.argv[sys.argv.index(name) + 1])
here, out, tag = pathlib.Path(__file__).parent, arg('--out'), sys.argv[1]
out.mkdir(parents=True, exist_ok=True)
stamp = lambda p: f'{p.stat().st_size} {zlib.crc32(p.read_bytes()):08x}'
files = {f.name.upper(): f for f in arg('--game').iterdir()}
text = files.get('DSUN_STRINGS.TXT')
mod = {f.name: f for f in arg('--mod-dos').iterdir()} if tag.endswith('o') else None
made = mod['DSUNLOG2.EXE' if tag == 'ds2o' else 'DSUNLOG.EXE'] if mod else files['CHARTRAN.EXE' if tag == 'ct' else 'DSUN.EXE']
more = (f'patched={stamp(made)}\\nhelper={stamp(mod["DSCLOG2.EXE" if tag == "ds2o" else "DSCLOG.EXE"])}\\n'
        if mod else '')
with open(out / 'image.bin', 'wb') as f:
    f.truncate(int((here / 'mem_size').read_text()))
shutil.copy(here / (tag + '.so'), out / 'game.so')
(out / 'built-from.txt').write_text(f'format=2\\ncode=CODE\\nsource={stamp(made)}\\n{more}'
                                    f'strings={stamp(text) if text and tag != "ct" else "none"}\\nmisses=0\\n')
with open(here / 'runs', 'a') as f:
    f.write(tag + '\\n')
""".replace('code=CODE', f'code={CODE}')


@unittest.skipUnless(os.environ.get('DS_METER_EXE') and os.name == 'posix', 'needs module-free dsun')
class Choice(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(tempfile.mkdtemp(prefix='buildchoice-'))
        cls.addClassCleanup(shutil.rmtree, cls.root, True)
        cls.exe = cls.root / 'dsun'
        shutil.copy(os.environ['DS_METER_EXE'], cls.exe)
        cls.tools = cls.root / 'builder' / 'tools'
        cls.tools.mkdir(parents=True)
        (cls.tools / 'build_game.py').write_text(BUILDER)
        (cls.root / 'm.c').write_text(MODULE)
        include = ['-I', str(REPO / 'runtime'), '-I', str(REPO / 'third_party/pcrecomp/runtime/recomp16')]
        for tag, (name, size) in dict(PROGRAM, ds1o=('DSUNLOG.EXE', 611408), ds2o=('DSUNLOG2.EXE', 634416)).items():
            subprocess.run(['gcc', '-shared', '-fPIC', '-w', f'-DTAG="{tag}"', f'-DEXE="{name}"', f'-DSIZE={size}',
                            f'-DVARIANT="{"obsidian" if tag in MOD else ""}"', *include, '-o',
                            str(cls.tools / f'{tag}.so'), str(cls.root / 'm.c')], check=True)
        size = subprocess.run(['gcc', '-E', '-P', '-x', 'c', *include, '-'], input='#include "runtime.h"\nMEM_SIZE\n',
                              text=True, capture_output=True, check=True).stdout.split('\n')[-2]
        (cls.tools / 'mem_size').write_text(str(eval(size.replace('u', '').replace('U', ''))))

    def setUp(self):
        shutil.rmtree(self.root / 'build', True)
        (self.tools / 'runs').write_text('')
        self.games = {}
        for tag, name in (('ds1', 'sl'), ('ds2', 'wotr')):
            folder = self.games[tag] = self.root / name
            shutil.rmtree(folder, True)
            folder.mkdir()
            (folder / 'DSUN.EXE').write_bytes(bytes(PROGRAM[tag][1]))
        self.games['ct'] = self.games['ds2']
        (self.games['ct'] / 'CHARTRAN.EXE').write_bytes(bytes(PROGRAM['ct'][1]))

    def mod(self, tag, patched, helper):
        """The Loader's prepared folder, holding this patched game and this helper."""
        folder = self.root / f'mod-{tag}'
        folder.mkdir(exist_ok=True)
        (folder / MOD[tag][1]).write_bytes(patched)
        (folder / MOD[tag][2]).write_bytes(helper)

    def start(self, tag, cwd=None, exe=None):
        """The builder's runs this start made (in the folder CWD, by the program EXE: else this one, in its own)."""
        args = (['--ds1', self.games['ds1'], '--ds2', self.games['ds2']] if tag == 'ct' else
                ['--game', self.games[MOD[tag][0]], '--cd', self.root / f'mod-{tag}'] if tag in MOD else ['--game', self.games[tag]])
        before = len((self.tools / 'runs').read_text().split())
        p = subprocess.run([exe or self.exe, *args, '--build-only', '--headless'], cwd=cwd or self.root, capture_output=True, timeout=60)
        self.assertEqual(p.returncode, 0, p.stderr.decode('utf-8', 'replace'))
        return len((self.tools / 'runs').read_text().split()) - before

    def test_built_once(self):
        for tag in PROGRAM:
            self.assertEqual([self.start(tag), self.start(tag)], [1, 0], tag)

    def test_another_program_of_the_same_size_is_built(self):
        for tag, (name, size) in PROGRAM.items():
            self.start(tag)
            (self.games[tag] / name).write_bytes(b'another' + bytes(size - 7))
            self.assertEqual([self.start(tag), self.start(tag)], [1, 0], tag)

    def test_a_build_an_older_program_made_is_built_again(self):
        # (0.2.7's builds: the same format, no code=; 0.3.4's: the number before)
        for tag in list(PROGRAM) + list(MOD):
            if tag in MOD:
                self.mod(tag, b'steady', b'helper 1')
            self.start(tag)
            stamp = self.root / 'build' / tag / 'built-from.txt'
            for older in ('', 'code=2\n', f'code={CODE - 1}\n'):
                stamp.write_text(stamp.read_text().replace(f'code={CODE}\n', older))
                self.assertEqual([self.start(tag), self.start(tag)], [1, 0], (tag, older))

    def test_the_mod_s_builds(self):
        # (two are kept: a setting switched there and back is not built again. A third takes the place of
        # the one not played last, and a new helper is built whatever the patched game is)
        for tag in MOD:
            starts = [(b'steady', b'helper 1', 1), (b'steady', b'helper 1', 0), (b'quick', b'helper 1', 1),
                      (b'steady', b'helper 1', 0), (b'quick', b'helper 1', 0), (b'third', b'helper 1', 1),
                      (b'quick', b'helper 1', 0), (b'steady', b'helper 1', 1), (b'steady', b'helper 2', 1),
                      (b'steady', b'helper 2', 0)]
            for n, (patched, helper, runs) in enumerate(starts):
                self.mod(tag, patched, helper)
                self.assertEqual(self.start(tag), runs, (tag, n, patched, helper))

    def test_a_translation_reaches_the_mod_s_build(self):
        for tag in MOD:
            self.mod(tag, b'steady', b'helper 1')
            self.start(tag)
            (self.games[MOD[tag][0]] / 'DSUN_STRINGS.TXT').write_bytes(b'QUIT\tNON\n')
            self.assertEqual([self.start(tag), self.start(tag)], [1, 0], tag)

    def test_a_module_in_the_folder_it_is_started_from_is_not_run(self):
        """A build/<tag> in the current folder was loaded before the player chose anything: a folder of another's
        making (a download, a shared one) had its code run by a start in it."""
        there = self.root / 'a download'
        shutil.rmtree(there, True)
        self.addCleanup(shutil.rmtree, there, True)
        ran = there / 'ran'
        source = '#include <stdio.h>\n__attribute__((constructor)) static void run(void) { FILE *f = fopen(RAN, "w"); if (f) fclose(f); }\n' + MODULE
        for tag, (name, size) in dict(PROGRAM, ds1o=('DSUNLOG.EXE', 611408), ds2o=('DSUNLOG2.EXE', 634416)).items():
            for at in (tag, 'previous/' + tag):
                folder = there / 'build' / at
                folder.mkdir(parents=True)
                (folder / 'built-from.txt').write_text(f'format=2\ncode={CODE}\nstrings=none\nmisses=0\n')
                with open(folder / 'image.bin', 'wb') as f:
                    f.truncate(int((self.tools / 'mem_size').read_text()))
                subprocess.run(['gcc', '-shared', '-fPIC', '-w', f'-DRAN="{ran}"', f'-DTAG="{tag}"', f'-DEXE="{name}"', f'-DSIZE={size}',
                                f'-DVARIANT="{"obsidian" if tag in MOD else ""}"', '-I', str(REPO / 'runtime'), '-I',
                                str(REPO / 'third_party/pcrecomp/runtime/recomp16'), '-o', str(folder / 'game.so'), '-x', 'c', '-'],
                               input=source, text=True, check=True)
        for tag in PROGRAM:
            self.assertEqual([self.start(tag, there), self.start(tag, there)], [1, 0], tag)
        for tag in MOD:
            self.mod(tag, b'steady', b'helper 1')
            self.assertEqual(self.start(tag, there), 1, tag)
        self.assertFalse(ran.exists(), "the current folder's module ran")
        self.assertEqual(sorted(p.name for p in (self.root / 'build').iterdir()), ['ct', 'ds1', 'ds1o', 'ds2', 'ds2o'])

    def test_a_developer_s_program_finds_the_checkout_s_builds(self):
        """The modules in the checkout's build/<tag>, for a program two folders down (build/cmake/dsun), wherever it is started."""
        checkout = self.root / 'checkout'
        self.addCleanup(shutil.rmtree, checkout, True)
        shutil.copytree(self.tools, checkout / 'tools')
        (checkout / 'build/cmake').mkdir(parents=True)
        exe = shutil.copy(self.exe, checkout / 'build/cmake/dsun')
        self.start('ds1')
        shutil.copytree(self.root / 'build/ds1', checkout / 'build/ds1')
        self.assertEqual(self.start('ds1', self.root / 'wotr', exe), 0)
        self.assertFalse((checkout / 'build/cmake/build').exists())

    def test_a_lower_case_program_is_the_same_one(self):
        for tag in ('ds1', 'ds2'):
            self.start(tag)
            (self.games[tag] / 'DSUN.EXE').rename(self.games[tag] / 'dsun.exe')
            self.assertEqual(self.start(tag), 0, tag)

    def test_a_translation_added_changed_and_taken_away(self):
        for tag in ('ds1', 'ds2'):
            self.start(tag)
            text = self.games[tag] / 'dsun_strings.txt'
            for words in (b'QUIT\tNO\n', b'QUIT\tNON\n', None):
                text.unlink() if words is None else text.write_bytes(words)
                self.assertEqual([self.start(tag), self.start(tag)], [1, 0], (tag, words))

    def test_a_game_folder_with_no_known_program_is_said(self):
        # (it ended with a line in the log alone)
        for tag in ('ds1', 'ds2'):
            (self.games[tag] / 'DSUN.EXE').write_bytes(b'a CD release of another size')
            p = subprocess.run([self.exe, '--game', self.games[tag], '--build-only', '--headless'], cwd=self.root,
                               capture_output=True, timeout=60)
            self.assertEqual(p.returncode, 1)
            self.assertIn(b"[say] That isn't the game's folder", p.stderr)

    def test_the_loader_s_files_are_waited_for(self):
        # (it builds as they are made, and goes on to the game, or ends, by the word in the Loader's file, or with the Loader)
        for tag in MOD:
            for word in (b'R', b'F', None):
                with self.subTest(tag=tag, word=word):
                    shutil.rmtree(self.root / 'build', True)
                    self.mod(tag, b'steady', b'helper 1')
                    files, log = self.root / 'files', self.root / 'log'
                    files.write_bytes(b'?')
                    command = [self.exe, '--game', self.games[MOD[tag][0]], '--cd', self.root / f'mod-{tag}', '--headless']
                    # (a Loader of its own, which can end first)
                    loader = subprocess.Popen([sys.executable, '-c', 'import os, subprocess, sys, time\n'
                                               'os.environ["DS_LOADER_START"] = f"{os.getpid()}:{sys.argv[1]}"\n'
                                               'p = subprocess.Popen(sys.argv[3:], stderr=open(sys.argv[2], "wb"))\n'
                                               'print(p.pid, flush=True)\nsys.stdin.read()\n', files, log, *command],
                                              cwd=self.root, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
                    pid = int(loader.stdout.readline())
                    try:
                        self.until(lambda: b"waiting for the Loader's files" in log.read_bytes())
                        self.assertTrue((self.root / 'build' / tag / 'game.so').exists())
                        time.sleep(.3)
                        self.assertNotIn(b'files: ', log.read_bytes())
                        self.assertEqual((self.root / 'files-answer').read_bytes(), b'G')  # (the game will be played)
                        if word == b'R':  # (made again by the Loader, once something took it away)
                            files.unlink()
                            time.sleep(.3)
                            self.assertNotIn(b'files: ', log.read_bytes())
                        if word:
                            files.write_bytes(word)
                        else:
                            loader.kill()
                        said = {b'R': b'files: ready', b'F': b'files: not made', None: b'files: the Loader has ended'}[word]
                        self.until(lambda: said in log.read_bytes())
                        self.assertFalse(files.exists())
                        if word != b'R':
                            time.sleep(.3)
                            self.assertTrue(log.read_bytes().rstrip().splitlines()[-1].startswith(b"[main] the Loader's files"))
                    finally:
                        with contextlib.suppress(ProcessLookupError):
                            os.kill(pid, 9)
                        loader.kill()
                        loader.communicate()

    def test_the_loader_is_told_that_a_build_alone_plays_nothing(self):
        for tag in MOD:
            for built in (False, True):
                with self.subTest(tag=tag, built=built):
                    self.mod(tag, b'steady', b'helper 1')
                    answer = self.root / 'files-answer'
                    answer.unlink(missing_ok=True)
                    (self.root / 'files').write_bytes(b'?')
                    subprocess.run([self.exe, '--game', self.games[MOD[tag][0]], '--cd', self.root / f'mod-{tag}', '--headless',
                                    '--build-only', '--build-yes'], cwd=self.root, check=True, timeout=60, capture_output=True,
                                   env=dict(os.environ, DS_LOADER_START=f"{os.getpid()}:{self.root / 'files'}"))
                    self.assertEqual(answer.read_bytes(), b'N')

    @unittest.skipUnless(shutil.which('Xvfb'), 'needs Xvfb')
    def test_not_now_ends_well(self):
        """Not now to the question before a first build is the player's choice: exit code 0, where the Loader wrote a crash
        report for 1 (mod issue 2121). Not with --build-only, whose 0 says that the game is built."""
        reads, w = os.pipe()
        screen = subprocess.Popen(['Xvfb', '-displayfd', str(w), '-screen', '0', '1280x800x24', '-nolisten', 'tcp'],
                                  pass_fds=(w,), stderr=subprocess.DEVNULL)
        os.close(w)
        self.addCleanup(screen.wait)
        self.addCleanup(screen.kill)
        with open(reads, 'rb') as f:
            display = ':' + f.readline().decode().strip()
        for tag in (*MOD, 'ds1', 'ds2'):
            for only, code in (([], 0), (['--build-only'], 1)):
                with self.subTest(tag=tag, only=only):
                    args = ['--game', self.games[MOD[tag][0] if tag in MOD else tag]]
                    if tag in MOD:
                        self.mod(tag, b'steady', b'helper 1')
                        args += ['--cd', self.root / f'mod-{tag}']
                    with open(self.root / 'log', 'wb') as log:
                        p = subprocess.Popen([self.exe, *args, *only], cwd=self.root, stderr=log,
                                             env=dict(os.environ, DISPLAY=display, SDL_VIDEODRIVER='x11'))
                    try:
                        # (SDL takes the signal by now and makes a quit event of it: the question's window closed, which is Not now)
                        self.until(lambda: int(Path(f'/proc/{p.pid}/status').read_text().split('SigCgt:')[1].split()[0], 16) >> 14 & 1)
                        p.terminate()
                        self.assertEqual(p.wait(30), code)
                    finally:
                        p.kill()
                        p.wait()
                    self.assertIn(b'not built (Not now)', (self.root / 'log').read_bytes())
                    self.assertEqual((self.tools / 'runs').read_text(), '')

    def until(self, there):
        end = time.monotonic() + 30
        while not there():
            self.assertLess(time.monotonic(), end)
            time.sleep(.02)


if __name__ == '__main__':
    unittest.main()
