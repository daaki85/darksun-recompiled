"""tools/converge.sh with its optional arguments left out (no game files: python3, cmake and the
program are stand-ins made here). `shift 4` with three arguments is an error that ends a POSIX shell
(dash, Debian's and Ubuntu's sh) whatever follows it: the script stopped before its first round, with
exit status 2 and nothing said.

And a round whose finder, lifter or compile fails: their output went through `| head -1`, `| cut` and
`| grep ... || true`, which hid the exit status, so the round ran the program of the build before, found
its misses again ("no new address") and the script ended as if the build had converged."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = """#!/bin/sh
# python3 tools/X.py ...: a line of output, or the failure $FAIL_TOOL asks of that tool
[ "$1" != "tools/$FAIL_TOOL" ] || { echo "$1: Traceback: boom"; exit 1; }
echo "$1: done"
"""
CMAKE = """#!/bin/sh
[ "$1" != --build ] || [ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
"""


class Converge(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='converge-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'b', 'c', 'g'):
            (self.root / d).mkdir()
        for name in ('converge.sh', 'step.sh'):                         # (step.sh: its step and compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('bin/python3', PYTHON3), ('bin/cmake', CMAKE),
                           ('c/dsun', '#!/bin/sh\necho "dsun $*" >&2\n')):   # (the run's log: what it was started with)
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)

    def run_script(self, *args, **env):
        env = dict(os.environ, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}", **env)
        out = subprocess.run(['sh', str(self.root / 'tools' / 'converge.sh'), *(str(self.root / d) for d in 'bcg'), *args],
                             capture_output=True, text=True, env=env)
        log = self.root / 'b' / 'converge.log'
        return out, log.read_text() if log.exists() else ''

    def test_seconds_left_out(self):
        out, log = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('round 1: 0 misses', out.stdout)
        self.assertIn('--headless --seconds 45\n', log)

    def test_seconds_and_more_arguments(self):
        out, log = self.run_script('7', '--input', '3:key=ESC')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('--headless --seconds 7 --input 3:key=ESC\n', log)

    def test_a_failed_step_stops_the_rounds(self):
        for tool in ('find_funcs.py', 'lift.py', 'lift_drivers.py'):
            with self.subTest(tool=tool):
                out, log = self.run_script(FAIL_TOOL=tool)
                self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
                self.assertIn(f'tools/{tool}: Traceback: boom', out.stdout + out.stderr)
                self.assertIn(f'converge.sh: "python3 tools/{tool} ', out.stderr)   # (the step that failed, named)
                self.assertNotIn('round 1:', out.stdout)
                self.assertEqual(log, '')                               # (the program of the build before was not run)

    def test_a_failed_compile_stops_the_rounds(self):
        out, log = self.run_script(FAIL_COMPILE='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertIn('converge.sh: the compile failed', out.stderr)
        self.assertNotIn('round 1:', out.stdout)
        self.assertEqual(log, '')


if __name__ == '__main__':
    unittest.main()
