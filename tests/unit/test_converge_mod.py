"""tools/converge_mod.sh stops at a relift that fails (no game files: the program, cmake and the
tools are stand-ins made here; the script's own Python, which reads the runs' logs, is the real one).
A round's relift ran `find_funcs.py | sed`, `lift.py | grep | tail` and `cmake --build | grep` in a
shell of its own whose exit status nobody read: after a failed lift or compile the script said "round
N relifted", ran the program of the round before three more times, and ended with "NOT CONVERGING
... a fault, not a missing entry"."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = f"""#!/bin/sh
# python3 tools/X.py BUILD: a line of output, or the failure $FAIL_TOOL asks of that tool; the lifter
# leaves its mark in the build's gen folder. Anything else (-c, -: the script's own Python) is the real one's.
case "$1" in tools/*) ;; *) exec "{sys.executable}" "$@";; esac
echo "python3 $1" >> "$CALLS"
[ "$1" != "tools/$FAIL_TOOL" ] || {{ echo "$1: Traceback: boom"; exit 1; }}
[ "$1" != tools/lift.py ] || {{ mkdir -p "$2/gen"; : > "$2/gen/lifted"; }}
echo "$1: done"
"""
CMAKE = """#!/bin/sh
# cmake -S . -B DIR, and cmake --build DIR: the compile makes the program from what the lifter left
echo "cmake $1" >> "$CALLS"
[ "$1" = --build ] || [ -z "$FAIL_CONFIGURE" ] || { echo "CMake Error: boom" >&2; exit 1; }
[ "$1" = --build ] || exit 0
[ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
[ ! -f build/ds1o/gen/lifted ] || : > "$2/built"
"""
DSUN = """#!/bin/sh
# the program: it reaches a routine of the helper's the build lacks, until a relift and a compile have made it
[ -f "$(dirname "$0")/built" ] || echo "12.5 [dispatch] no function at B1234 (ds=1F00 ss:sp=2000:FF00)" >&2
"""


@unittest.skipUnless(all(shutil.which(tool) for tool in ('flock', 'timeout', 'seq')), 'needs flock, timeout and seq')
class ConvergeMod(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='convergemod-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'mod', 'game/ds1', 'build/cmake', 'build/ds1o'):
            (self.root / d).mkdir(parents=True)
        for name in ('converge_mod.sh', 'step.sh'):                     # (step.sh: its step and compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('bin/python3', PYTHON3), ('bin/cmake', CMAKE), ('build/cmake/dsun', DSUN)):
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)
        for name, text in (('game/ds1/DUMMY.TXT', 'no game here\n'), ('build/ds1o/image.bin', ''),
                           ('build/ds1o/layout.json', '{"tsr": {}}\n'), ('build/ds1o/functions.json', '{}\n'),
                           ('build/ds1o/misses.txt', '0B000\n')):
            (self.root / name).write_text(text)

    def run_script(self, **env):
        mine = {k: v for k, v in os.environ.items() if k not in ('RAVAGER', 'DSUN', 'PENS_SAVE')}   # (the script reads them)
        env = dict(mine, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}", CALLS=str(self.root / 'calls.txt'),
                   DS_RULES='FF3FFFF5', ROUNDS='6', **env)
        out = subprocess.run(['sh', str(self.root / 'tools' / 'converge_mod.sh'), str(self.root / 'mod')],
                             capture_output=True, text=True, env=env, timeout=120)
        calls = self.root / 'calls.txt'
        return out, calls.read_text().splitlines() if calls.exists() else []

    def test_a_miss_is_kept_relifted_and_gone(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("kept ['B1234']", out.stdout)
        self.assertIn('round 1 relifted', out.stdout)
        self.assertIn('clean after round 2', out.stdout)
        self.assertIn('CONVERGE_DONE', out.stdout)
        self.assertEqual((self.root / 'build/ds1o/misses.txt').read_text().split(), ['0B000', 'B1234'])
        self.assertEqual(calls, ['python3 tools/find_funcs.py', 'python3 tools/lift.py', 'cmake -S', 'cmake --build'])

    def test_a_failed_relift_stops_the_rounds(self):
        for tool in ('find_funcs.py', 'lift.py'):
            with self.subTest(tool=tool):
                self.setUp()                                            # (a tree of its own: no round has run in it)
                out, calls = self.run_script(FAIL_TOOL=tool)
                self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
                self.assertIn(f'tools/{tool}: Traceback: boom', out.stdout + out.stderr)
                self.assertIn(f'converge_mod.sh: "python3 tools/{tool} build/ds1o" failed', out.stderr)
                self.assertNotIn('relifted', out.stdout)
                self.assertNotIn('NOT CONVERGING', out.stdout)          # (not the verdict of a fault in the helper)
                self.assertNotIn('CONVERGE_DONE', out.stdout)
                self.assertEqual(calls[-1], f'python3 tools/{tool}')    # (nothing ran after it: one round)
                self.assertEqual(calls.count('python3 tools/find_funcs.py'), 1)

    def test_a_failed_compile_stops_the_rounds(self):
        out, calls = self.run_script(FAIL_COMPILE='1')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: the compile failed', out.stderr)
        self.assertNotIn('relifted', out.stdout)
        self.assertNotIn('NOT CONVERGING', out.stdout)
        self.assertEqual(calls.count('cmake --build'), 1)

    def test_a_failed_configure_stops_the_rounds(self):
        out, calls = self.run_script(FAIL_CONFIGURE='1')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: cmake could not configure build/cmake', out.stderr)
        self.assertNotIn('relifted', out.stdout)
        self.assertEqual(calls[-1], 'cmake -S')

    def test_no_program_is_not_converged(self):
        """With no program to run (not built yet, a wrong $DSUN) no run's log has a miss in it: that
        counted as a clean round, and the script ended with CONVERGE_DONE and exit status 0."""
        (self.root / 'build/cmake/dsun').unlink()
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: no program build/cmake/dsun', out.stderr)
        self.assertNotIn('clean after round', out.stdout)
        self.assertNotIn('CONVERGE_DONE', out.stdout)


if __name__ == '__main__':
    unittest.main()
