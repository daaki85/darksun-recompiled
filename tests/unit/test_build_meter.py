"""Run the actual module-free executable with recorded pipe input and SDL's dummy driver.
Set DS_METER_EXE to the executable built with -DGAME_BUILDS=none on Linux.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(os.environ.get('DS_METER_EXE') and os.name == 'posix', 'needs module-free dsun')
class Meter(unittest.TestCase):
    def test_split_records_failure_and_headless(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = root / 'dsun'
            shutil.copy(os.environ['DS_METER_EXE'], exe)
            (root / 'DSUN.EXE').write_bytes(bytes(611408))
            script = root / 'builder/tools/build_game.py'
            script.parent.mkdir(parents=True)
            script.write_text(r"""
import pathlib, sys, time
out = pathlib.Path(sys.argv[sys.argv.index('--out') + 1])
out.mkdir(parents=True, exist_ok=True)
(out / 'build.log').write_text('compiler diagnostic')
print('2% | step 1 of 8: reading | 0:01 so far', flush=True)
print('43% | step 7 of 8: comp', end='', flush=True)
time.sleep(.12)
print('iling | 8 of 65 files done, 4 compiling | 1:30 so far | about 2 minutes left\r')
print('The build stopped: the compiler stopped:')
print('one long diagnostic that wraps beyond the edge of the narrow dialog without losing text')
print('(The whole log is build.log.)')
sys.exit(1)
""")
            for headless in (False, True):
                shot = root / f'meter-{headless}.bmp'
                error = root / f'error-{headless}.bmp'
                env = dict(os.environ, DISPLAY=':0', SDL_VIDEODRIVER='dummy',
                           DS_PROGRESS_SHOT=str(shot), DS_DIALOG_SHOT=str(error))
                cmd = [exe, '--game', root, '--build-only', '--build-yes']
                if headless:
                    cmd.append('--headless')
                result = subprocess.run(cmd, cwd=root, env=env, capture_output=True, timeout=10)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(shot.exists(), not headless)
                self.assertEqual(error.exists(), not headless)
                if not headless:
                    self.assertIn(b'the compiler stopped: one long diagnostic', result.stderr)
                    self.assertTrue(error.read_bytes().startswith(b'BM'))
                    # The 43% fill must reach 40% of the trough but stop before 45%.
                    bmp = shot.read_bytes()
                    offset = int.from_bytes(bmp[10:14], 'little')
                    height = int.from_bytes(bmp[22:26], 'little')
                    self.assertEqual(height, 40 + 328)
                    row = offset + (height - 1 - (40 + 156)) * 684 * 4

                    def pixel(x):
                        return bmp[row + x * 4:row + x * 4 + 3]

                    # Compare with filled and empty reference points so the test
                    # also works when the picker's shared palette changes.
                    self.assertNotEqual(pixel(61), pixel(540))
                    self.assertEqual(pixel(255), pixel(61))
                    self.assertEqual(pixel(280), pixel(540))
