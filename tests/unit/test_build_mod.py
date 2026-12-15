"""tools/build_mod.sh stops at a step that fails (no game files: python3 and cmake are stand-ins made
here, the mod's folder an empty one with a dummy helper). The finder's, the lifter's and the driver
lifter's output went through `| sed -n 1p` and `| cut`, which hid their exit status, and the compile's
through `| grep ... || true`: a failed lift ended in "run: build/cmake/dsun --mod ..." and exit status 0
with the files of an earlier build, and tools/build_all.sh, which runs this script for the mod's two
builds (SKIP_CMAKE=1), went on to compile them."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = """#!/bin/sh
# python3 tools/X.py ... (or -c, or -): two lines of output, or the failure $FAIL_TOOL asks of that tool
echo "python3 $1" >> "$CALLS"
[ "$1" != "tools/$FAIL_TOOL" ] || { echo "$1: Traceback: boom"; exit 1; }
echo "$1: working"; echo "$1: done"
"""
CMAKE = """#!/bin/sh
echo "cmake $1" >> "$CALLS"
[ "$1" != --build ] || [ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
"""


class BuildMod(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildmod-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'mod/dos', 'build/cmake'):
            (self.root / d).mkdir(parents=True)
        for name in ('build_mod.sh', 'step.sh'):                        # (step.sh: its step and compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('tools/entries.sh', '#!/bin/sh\n'), ('tools/game_strings.sh', '#!/bin/sh\n'),
                           ('bin/python3', PYTHON3), ('bin/cmake', CMAKE)):
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)
        for helper in ('DSCLOG.EXE', 'DSCLOG2.EXE'):
            (self.root / 'mod' / 'dos' / helper).write_bytes(b'a dummy helper')

    def run_script(self, *args, **env):
        mine = {k: v for k, v in os.environ.items() if k not in ('RAVAGER', 'SKIP_CMAKE')}   # (the script reads both)
        env = dict(mine, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}",
                   CALLS=str(self.root / 'calls.txt'), **env)
        out = subprocess.run(['sh', str(self.root / 'tools' / 'build_mod.sh'), str(self.root / 'mod'), *args],
                             capture_output=True, text=True, env=env)
        return out, (self.root / 'calls.txt').read_text().splitlines()

    def test_every_step_works(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('run: build/cmake/dsun --mod', out.stdout)
        self.assertIn('tools/find_funcs.py: working', out.stdout)
        self.assertNotIn('tools/find_funcs.py: done', out.stdout)       # (the finder's first line only)
        self.assertIn('tools/lift.py: done', out.stdout)
        self.assertEqual(calls[-1], 'cmake --build')

    def test_a_failed_step_stops_the_build(self):
        for tool in ('find_funcs.py', 'lift.py', 'lift_drivers.py'):
            with self.subTest(tool=tool):
                (self.root / 'calls.txt').unlink(missing_ok=True)
                out, calls = self.run_script(FAIL_TOOL=tool)
                self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
                self.assertIn(f'tools/{tool}: Traceback: boom', out.stdout + out.stderr)
                self.assertIn(f'build_mod.sh: "python3 tools/{tool} ', out.stderr)   # (the step that failed, named)
                self.assertNotIn('run:', out.stdout)
                self.assertEqual(calls[-1], f'python3 tools/{tool}')    # (nothing ran after it)

    def test_a_failed_step_fails_build_all_s_run_of_it(self):
        """SKIP_CMAKE=1, as tools/build_all.sh runs it: the lifter's failure is the script's."""
        out, calls = self.run_script(FAIL_TOOL='lift.py', SKIP_CMAKE='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(calls[-1], 'python3 tools/lift.py')

    def test_a_failed_step_of_the_sequel_s_build(self):
        out, calls = self.run_script('ravager', FAIL_TOOL='lift_drivers.py')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('build_mod.sh: "python3 tools/lift_drivers.py game/ds2/RESOURCE.GFF build/ds2o" failed', out.stderr)

    def test_failed_compile_is_not_built(self):
        out, calls = self.run_script(FAIL_COMPILE='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertIn('build_mod.sh: the compile failed', out.stderr)
        self.assertNotIn('run:', out.stdout)


class ModFolderName(unittest.TestCase):
    """The mod's folder as data, never as Python's code: a folder named "Player's Mod" stopped both builds
    at once with "SyntaxError: unterminated string literal" (Codex, #230). The real python3 here; the
    Loader's modules stand-ins, and the image step a stop at exit status 42 (nothing is translated)."""
    def test_a_quote_in_the_folders_name(self):
        root = Path(tempfile.mkdtemp(prefix="buildmod-name-"))
        self.addCleanup(shutil.rmtree, root, True)
        (root / 'tools').mkdir()
        for name in ('build_mod.sh', 'step.sh'):
            shutil.copy(REPO / 'tools' / name, root / 'tools')
        (root / 'tools' / 'build_image.py').write_text("print('reached the image step')\nraise SystemExit(42)\n")
        for folder in ("Players Mod", "Player's Mod", 'Say "Mod"'):
            mod = root / folder / 'dsloader'
            mod.mkdir(parents=True)
            (mod / '__init__.py').touch()
            (mod / 'launch.py').write_text('def load_settings(): return {}\ndef prepare_patched_game(path): return None\n')
            (mod / 'ravager.py').write_text('def prepare(*args): return None\n')
            for args in ([], ['ravager']):
                env = {k: v for k, v in os.environ.items() if k not in ('RAVAGER', 'SKIP_CMAKE')}
                out = subprocess.run(['sh', str(root / 'tools' / 'build_mod.sh'), str(root / folder), *args],
                                     capture_output=True, text=True, env=env)
                self.assertEqual(out.returncode, 42, f'{folder} {args}: {out.stdout}{out.stderr}')
                self.assertIn('reached the image step', out.stdout)


if __name__ == '__main__':
    unittest.main()
