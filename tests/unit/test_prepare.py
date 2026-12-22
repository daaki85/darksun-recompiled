"""--prepare, --game=DIR and --data / RECOMPLAUNCHER_DATA: the RecompLauncher setup step.

The actual module-free executable with a fake builder; set DS_METER_EXE to it (as
test_build_meter.py does).
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[2]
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
(out / 'built-from.txt').write_text(f'format=2\ncode=1\ntag={tag}\nsource={len(exe)} {zlib.crc32(exe):08x}\nstrings=none\nentries=known\nmisses=0\n')
print('Built in 1:00 (60 seconds).', flush=True)
'''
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
                subprocess.run([str(self.exe), '--headless', '--build-yes', '--seconds', '1', f'--game={self.game}'],
                               env=self.env, capture_output=True, text=True, timeout=30)
                log = (self.root / 'recompdata/dsun.log').read_text(errors='replace')
                self.assertIn('[main] Dark Sun: Shattered Lands: game', log)   # (it got past the CD)
                self.assertEqual("the CD's files are missing" in log, not there, log)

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
