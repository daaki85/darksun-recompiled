"""tools/build_all.sh stops at a step that fails (no game files: python3 and cmake are stand-ins made
here, and the "game" an empty file). Its steps' output went through `| tail -1`, which hid their exit
status, and the compile's through `| grep ... || true`: with an earlier build's program still in
build/cmake a failed lift or compile ended in "built: build/cmake/dsun" and exit status 0. And with a
mod folder given that is none (a mistyped path) it built the games without the mod's, with no word."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = """#!/bin/sh
# python3 tools/X.py ...: two lines of output, or the failure $FAIL_TOOL asks of that tool
echo "python3 $1" >> "$CALLS"
[ "$1" != "tools/$FAIL_TOOL" ] || { echo "$1: Traceback: boom"; exit 1; }
echo "$1: working"; echo "$1: done"
"""
CMAKE = """#!/bin/sh
echo "cmake $1" >> "$CALLS"
[ "$1" != --build ] || [ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
"""


class BuildAll(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildall-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'game/ds1', 'third_party/pcrecomp/tools', 'build/cmake'):
            (self.root / d).mkdir(parents=True)
        for name in ('build_all.sh', 'step.sh'):                        # (step.sh: its step and compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('tools/apply_patches.sh', '#!/bin/sh\n'), ('tools/entries.sh', '#!/bin/sh\n'),
                           ('tools/game_strings.sh', '#!/bin/sh\n'), ('bin/python3', PYTHON3), ('bin/cmake', CMAKE),
                           ('build/cmake/dsun', 'the program of an earlier build\n')):
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)
        (self.root / 'game' / 'ds1' / 'DSUN.EXE').write_bytes(b'')

    def run_script(self, *args, **env):
        mine = {k: v for k, v in os.environ.items() if k not in ('MOD', 'OPENDS')}   # (the script reads them)
        env = dict(mine, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}",
                   CALLS=str(self.root / 'calls.txt'), **env)
        out = subprocess.run(['sh', str(self.root / 'tools' / 'build_all.sh'), *args], capture_output=True, text=True, env=env)
        calls = self.root / 'calls.txt'
        return out, calls.read_text().splitlines() if calls.exists() else []

    def test_every_step_works(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('built: build/cmake/dsun', out.stdout)
        self.assertIn('tools/lift.py: done', out.stdout)
        self.assertNotIn('tools/lift.py: working', out.stdout)          # (a step's last line only)
        self.assertEqual(calls[-1], 'cmake --build')

    def test_failed_lift_stops_the_build(self):
        out, calls = self.run_script(FAIL_TOOL='lift.py')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('tools/lift.py: Traceback: boom', out.stdout + out.stderr)
        self.assertNotIn('built:', out.stdout)
        self.assertEqual(calls[-1], 'python3 tools/lift.py')            # (nothing ran after it)

    def test_failed_compile_is_not_built(self):
        out, calls = self.run_script(FAIL_COMPILE='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertNotIn('built:', out.stdout)

    def mod_stand_in(self):
        """The mod's folder as far as the script looks at it, and a build_mod.sh that notes its call."""
        (self.root / 'mod/dsloader').mkdir(parents=True)
        (self.root / 'mod/dsloader/launch.py').write_text('')
        (self.root / 'tools/build_mod.sh').write_text('#!/bin/sh\necho "build_mod.sh $*" >> "$CALLS"\necho "the mod: done"\n')
        return str(self.root / 'mod')

    def test_the_mods_build_with_its_folder(self):
        mod = self.mod_stand_in()
        for how in ({'args': [mod]}, {'env': {'MOD': mod}}):
            with self.subTest(how=how):
                out, calls = self.run_script(*how.get('args', []), **how.get('env', {}))
                self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
                self.assertIn(f'build_mod.sh {mod}', calls)
                self.assertIn('built: build/cmake/dsun', out.stdout)
                (self.root / 'calls.txt').unlink()

    def test_a_mod_folder_that_is_none_stops_the_build(self):
        """The mod's build was asked for (the argument, or $MOD) with a folder that is not the mod's:
        the script skipped it without a word, built the games alone and ended in "built:"."""
        self.mod_stand_in()
        none = str(self.root / 'mdo')                                   # (a mistyped path)
        for how in ({'args': [none]}, {'env': {'MOD': none}}):
            with self.subTest(how=how):
                out, calls = self.run_script(*how.get('args', []), **how.get('env', {}))
                self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
                self.assertIn(f'build_all.sh: no mod in {none}', out.stderr)
                self.assertNotIn('built:', out.stdout)
                self.assertEqual(calls, [])                             # (said before the build, not after it)


if __name__ == '__main__':
    unittest.main()
