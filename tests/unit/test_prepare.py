"""--prepare, --game=DIR and --data / RECOMPLAUNCHER_DATA: the RecompLauncher setup step.

The actual module-free executable with a fake builder; set DS_METER_EXE to it (as
test_build_meter.py does).
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
from build_game import CODE  # noqa: E402  (the number the program asks a build for: written by the stand-in builder too)
MEM_SIZE = 1024 * 1024 + 65536
MODULE_C = r'''
#include "runtime.h"
#include "dsmodule.h"
static const DispEntry dummy[] = { { 0, 0 } };
static const GameDesc g = { .tag = "ds1", .title = "Dark Sun: Shattered Lands", .exe = "DSUN.EXE",
                            .exe_size = 611408, .cd_sub = "", .build = "ds1", .variant = "", .tsr_exe = "",
                            .dispatch = dummy, .ndispatch = 1 };
const GameDesc *ds_module_init(const DsRuntimeApi *api)
{
    if (!api || api->abi != DS_MODULE_ABI || api->game_size != (int)sizeof(GameDesc)) return 0;
    return &g;
}
'''
BUILDER = r'''
import os, pathlib, shutil, sys, zlib
tag = sys.argv[1]
out = pathlib.Path(sys.argv[sys.argv.index('--out') + 1])
root = pathlib.Path(__file__).resolve().parents[2]
out.mkdir(parents=True, exist_ok=True)
with open(root / 'runs', 'a') as f:
    f.write(tag + '\n')
print('[1/8] Reading the game', flush=True)
print('5% | step 1 of 8: Reading | 0:01 so far', flush=True)
print('100% | step 8 of 8: Done | 1:00 so far', flush=True)
(out / 'image.bin').write_bytes(b'')
os.truncate(out / 'image.bin', MEM_SIZE)
shutil.copyfile(MODULE, out / 'game.so')
exe = next(f for f in pathlib.Path(sys.argv[sys.argv.index('--game') + 1]).iterdir() if f.name.upper() == 'DSUN.EXE').read_bytes()
(out / 'built-from.txt').write_text(f'format=2\ncode=CODE\ntag={tag}\nsource={len(exe)} {zlib.crc32(exe):08x}\nstrings=none\nentries=known\nmisses=0\n')
print('Built in 1:00 (60 seconds).', flush=True)
'''.replace('code=CODE', f'code={CODE}')
FAILING = r'''
import pathlib, sys
out = pathlib.Path(sys.argv[sys.argv.index('--out') + 1])
out.mkdir(parents=True, exist_ok=True)
print('43% | step 7 of 8: Compiling | 8 of 65 files done', flush=True)
print('The build stopped: the compiler stopped:', flush=True)
print('one long diagnostic', flush=True)
print('(The whole log is build.log.)', flush=True)
sys.exit(1)
'''


def build_module_so(folder: Path) -> Path:
    src = folder / 'module.c'
    src.write_text(MODULE_C)
    so = folder / 'module.so'
    cc = shutil.which('cc') or shutil.which('gcc')
    if not cc:
        raise unittest.SkipTest('needs cc for the fake module')
    subprocess.run([cc, '-shared', '-fPIC', '-I', str(REPO / 'runtime'),
                    '-I', str(REPO / 'third_party/pcrecomp/runtime/recomp16'),
                    str(src), '-o', str(so)], check=True)
    return so


@unittest.skipUnless(os.environ.get('DS_METER_EXE') and os.name == 'posix', 'needs module-free dsun')
class Prepare(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.exe = self.root / 'dsun'
        shutil.copy(os.environ['DS_METER_EXE'], self.exe)
        self.module = build_module_so(self.root)
        self.script = self.root / 'builder/tools/build_game.py'
        self.script.parent.mkdir(parents=True)
        self.game = self.root / 'game'
        self.game.mkdir()
        (self.game / 'DSUN.EXE').write_bytes(bytes(611408))
        self.env = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
        self.env.update(PYTHON=sys.executable, RECOMPLAUNCHER_DATA=str(self.root / 'recompdata'))

    def script_write(self, text):
        self.script.write_text(text.replace('MODULE', repr(str(self.module))).replace('MEM_SIZE', str(MEM_SIZE)))

    def runs(self):
        f = self.root / 'runs'
        return f.read_text().splitlines() if f.exists() else []

    def test_builds_under_data_and_skips_when_current(self):
        self.script_write(BUILDER)
        first = subprocess.run([str(self.exe), '--prepare', f'--game={self.game}'], env=self.env,
                               capture_output=True, text=True, timeout=20)
        self.assertEqual(first.returncode, 0, first.stderr)
        out = first.stdout.splitlines()
        self.assertTrue(any(l.startswith('progress 0.05 step 1 of 8: Reading, 0:01 so far') for l in out), out)
        self.assertTrue(any(l.startswith('progress 1.00 step 8 of 8: Done, 1:00 so far') for l in out), out)
        self.assertIn('progress 1 Built', out)
        self.assertIn('[1/8] Reading the game', first.stderr)
        self.assertIn('Built in 1:00', first.stderr)
        data = self.root / 'recompdata/build/ds1'
        self.assertEqual((data / 'image.bin').stat().st_size, MEM_SIZE)
        self.assertTrue((data / 'game.so').is_file())
        self.assertIn('tag=ds1', (data / 'built-from.txt').read_text())
        self.assertTrue((self.root / 'recompdata/saves/shatteredlands').is_dir())
        self.assertFalse((self.root / 'build').exists(), 'the module went beside dsun')
        self.assertEqual(self.runs(), ['ds1'])

        second = subprocess.run([str(self.exe), '--prepare', f'--game={self.game}'], env=self.env,
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(second.returncode, 0, second.stderr)
        self.assertEqual(second.stdout.strip(), 'progress 1 Already built')
        self.assertEqual(self.runs(), ['ds1'], 'the builder ran again')

        # a normal start finds that module under the data folder too, and logs there
        start = subprocess.run([str(self.exe), '--headless', '--build-only', '--build-yes',
                                f'--game={self.game}'], env=self.env, capture_output=True, text=True, timeout=20)
        self.assertEqual(start.returncode, 0, start.stderr)
        self.assertTrue((self.root / 'recompdata/dsun.log').is_file())
        again = subprocess.run([str(self.exe), '--headless', '--build-only', '--build-yes',
                                f'--game={self.game}'], env=self.env, capture_output=True, text=True, timeout=20)
        self.assertEqual(again.returncode, 0, again.stderr)
        self.assertTrue((self.root / 'recompdata/dsun.log').is_file())
        self.assertTrue((self.root / 'recompdata/dsun-previous.log').is_file())
        self.assertEqual(self.runs(), ['ds1'])

    def test_failure_keeps_the_reason(self):
        self.script_write(FAILING)
        result = subprocess.run([str(self.exe), '--prepare', f'--game={self.game}'], env=self.env,
                                capture_output=True, text=True, timeout=20)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('progress 0.43 step 7 of 8: Compiling, 8 of 65 files done', result.stdout)
        self.assertIn('The build stopped: the compiler stopped:', result.stderr)
        self.assertIn('one long diagnostic', result.stderr)
        self.assertFalse((self.root / 'recompdata/build/ds1/game.so').exists())

    def test_two_games_and_data_flag(self):
        self.script_write(BUILDER)
        game2 = self.root / 'game2'
        game2.mkdir()
        (game2 / 'DSUN.EXE').write_bytes(bytes(634416))
        data = self.root / 'otherdata'
        result = subprocess.run([str(self.exe), '--prepare', f'--game={self.game}', f'--game={game2}',
                                 f'--data={data}'], env=self.env,
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue((data / 'build/ds1/game.so').is_file())
        self.assertTrue((data / 'build/ds2/game.so').is_file())
        self.assertTrue((data / 'build/ds1/image.bin').is_file())
        self.assertEqual(self.runs(), ['ds1', 'ds2'])

    def test_the_game_folders_own_cd_is_read(self):
        """Wake with a data folder: a cd folder unpacked before is the CD, with no game.gog there; with
        neither, the log says the CD is missing."""
        global MODULE_C
        plain = MODULE_C
        MODULE_C = (plain.replace('"ds1"', '"ds2"').replace('611408', '634416')
                    .replace('.cd_sub = ""', '.cd_sub = "cd"'))
        try:
            self.module = build_module_so(self.root)
        finally:
            MODULE_C = plain
        self.script_write(BUILDER)
        (self.game / 'DSUN.EXE').write_bytes(bytes(634416))
        for there in (False, True):
            with self.subTest(cd=there):
                if there:
                    (self.game / 'cd').mkdir()
                    (self.game / 'cd/GPLDATA.GFF').write_bytes(b'x')
                subprocess.run([str(self.exe), '--headless', '--build-yes', '--seconds', '1', f'--game={self.game}'],
                               env=self.env, capture_output=True, text=True, timeout=30)
                log = (self.root / 'recompdata/dsun.log').read_text(errors='replace')
                self.assertIn('[main] Dark Sun: Shattered Lands: game', log)   # (it got past the CD)
                self.assertEqual("the CD's files are missing" in log, not there, log)

    def prepare(self, *args, cwd=None, code=0):
        r = subprocess.run([str(self.exe), '--prepare', *args], env=self.env, cwd=cwd, capture_output=True, text=True, timeout=20)
        self.assertEqual(r.returncode, code, r.stdout + r.stderr)
        return r

    def test_the_other_games_folder_is_refused(self):
        """#339: RecompLauncher can only see that a folder has a DSUN.EXE, and both games' have."""
        self.script_write(BUILDER)
        ravager = self.root / 'ravager'
        ravager.mkdir()
        (ravager / 'DSUN.EXE').write_bytes(bytes(634416))
        r = self.prepare(f'--game-ds1={ravager}', f'--game-ds2={ravager}', code=1)
        self.assertIn("wrong-input ds1 This folder holds Wake of the Ravager, not Shattered Lands.", r.stdout)
        r = self.prepare(f'--game-ds1={self.game}', f'--game-ds2={self.game}', code=1)
        self.assertIn("wrong-input ds2 This folder holds Shattered Lands, not Wake of the Ravager.", r.stdout)
        self.assertIn('wrong-input ds2 This folder has no', self.prepare(f'--game-ds2={self.root}', code=1).stdout)
        self.prepare(f'--game-ds1={self.game}', f'--game-ds2={ravager}')
        self.assertEqual(self.runs(), ['ds1', 'ds1', 'ds2'][-len(self.runs()):])
        for args in ([], ['--obsidian']):
            r = subprocess.run([str(self.exe), *args, f'--game-ds1={ravager}'], env=self.env, capture_output=True, text=True, timeout=20)
            self.assertEqual(r.returncode, 1)
            log = (self.root / 'recompdata/dsun.log').read_text()
            self.assertIn("[say] That is the other game's folder", log)

    def test_the_launchers_file_names_the_game_each_folder_must_hold(self):
        text = json.loads((REPO / 'recomplauncher.json').read_text(encoding='utf-8'))
        ids = [i['id'] for i in text['inputs']]
        self.assertEqual(text['prepare']['args'][1:], [f'--game-{i}={{input:{i}}}' for i in ids])
        for game in text['games']:
            self.assertEqual(game['args'][-1], f"--game-{game['inputs'][0]}={{input:{game['inputs'][0]}}}")
            # (the Obsidian Edition needs both games: the setup step remembers the second one's folder too)
            self.assertEqual(len(game['inputs']), 2 if '--obsidian' in game['args'] else 1)

    def test_a_saves_folder_that_cannot_be_made_stops_the_setup_and_the_start(self):
        """#340: a file where the folder should be (a locked folder and a full disk end the same way)."""
        self.script_write(BUILDER)
        self.prepare(f'--game={self.game}')
        saves = self.root / 'recompdata/saves'
        shutil.rmtree(saves)
        saves.write_text('in the way')
        r = self.prepare(f'--game={self.game}', code=1)
        self.assertNotIn('Already built', r.stdout)
        self.assertIn("The game can't be saved", r.stderr)
        r = subprocess.run([str(self.exe), '--headless', '--seconds', '1', f'--game={self.game}'], env=self.env,
                           capture_output=True, text=True, timeout=20)
        self.assertEqual(r.returncode, 1)
        self.assertIn("[say] The game can't be saved", (self.root / 'recompdata/dsun.log').read_text())
        saves.unlink()
        self.assertIn('Already built', self.prepare(f'--game={self.game}').stdout)
        self.assertEqual(list((saves / 'shatteredlands').iterdir()), [])   # (nothing left of the check)

    def test_the_check_of_the_saves_folder_leaves_what_is_there(self):
        """#354: it wrote over a file that had the name it used, and took it away."""
        self.script_write(BUILDER)
        saves = self.root / 'recompdata/saves/shatteredlands'
        saves.mkdir(parents=True)
        mine = {name: f'mine: {name}' for name in ('.write-test', '.write-test-0', '.write-test-1')}
        for name, text in mine.items():
            (saves / name).write_text(text)
        self.prepare(f'--game={self.game}')
        self.assertEqual({p.name: p.read_text() for p in saves.iterdir()}, mine)

    def test_a_damaged_module_is_built_again(self):
        """#347: its stamp and its image are as they were, and it can't be loaded."""
        self.script_write(BUILDER)
        self.prepare(f'--game={self.game}')
        (self.root / 'recompdata/build/ds1/game.so').write_bytes(b'x')
        r = self.prepare(f'--game={self.game}')
        self.assertIn('progress 1 Built', r.stdout)
        self.assertEqual(self.runs(), ['ds1', 'ds1'])

    def test_a_relative_folder_is_remembered_whole(self):
        """#350: the next start is from another folder."""
        self.script_write(BUILDER)
        self.prepare('--game=game', cwd=self.root)
        self.assertIn(f'ds1={self.game.resolve()}\n', (self.root / 'recompdata/dsun.ini').read_text())

    def test_an_unwritable_cache_is_named(self):
        """#349: with a data folder the CD is unpacked there, and the game's folder is not at fault."""
        global MODULE_C
        plain = MODULE_C
        MODULE_C = plain.replace('"ds1"', '"ds2"').replace('611408', '634416').replace('.cd_sub = ""', '.cd_sub = "cd"')
        try:
            self.module = build_module_so(self.root)
        finally:
            MODULE_C = plain
        self.script_write(BUILDER)
        (self.game / 'DSUN.EXE').write_bytes(bytes(634416))
        image = bytearray(24 * 2352)
        image[16 * 2352 + 24:16 * 2352 + 30] = b'\x01CD001'
        (self.game / 'game.gog').write_bytes(image)
        self.prepare(f'--game={self.game}')
        cache = self.root / 'recompdata/cache'
        shutil.rmtree(cache)
        cache.write_text('in the way')
        r = subprocess.run([str(self.exe), '--headless', '--seconds', '1', f'--game={self.game}'], env=self.env,
                           capture_output=True, text=True, timeout=20)
        self.assertEqual(r.returncode, 1)
        self.assertIn(f'* The folder is {cache}/ds2.', (self.root / 'recompdata/dsun.log').read_text())

    def test_a_folder_that_is_no_game_fails(self):
        self.script_write(BUILDER)
        empty = self.root / 'empty'
        empty.mkdir()
        result = subprocess.run([str(self.exe), '--prepare', f'--game={empty}'], env=self.env,
                                capture_output=True, text=True, timeout=20)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('not a Dark Sun game folder', result.stderr)


if __name__ == '__main__':
    unittest.main()
