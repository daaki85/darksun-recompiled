"""tools/rebuild.sh fails when its compile fails (no game files: python3 and cmake are stand-ins made
here). The compile's output went through `| grep -E "error|FAILED" || true`: its errors were shown and
the script ended with exit status 0, the program of the build before still in build/cmake."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = """#!/bin/sh
# python3 tools/X.py ...: a line of output, or the failure $FAIL_TOOL asks of that tool
echo "python3 $1" >> "$CALLS"
[ -z "$ARGS_LOG" ] || echo "$@" >> "$ARGS_LOG"
[ "$1" != "tools/$FAIL_TOOL" ] || { echo "$1: Traceback: boom"; exit 1; }
echo "$1: done"
"""
CMAKE = """#!/bin/sh
echo "cmake $1" >> "$CALLS"
[ "$1" != --build ] || [ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
"""


class Rebuild(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='rebuild-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin'):
            (self.root / d).mkdir()
        for name in ('rebuild.sh', 'step.sh'):                          # (step.sh: its compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('tools/entries.sh', '#!/bin/sh\n'), ('bin/python3', PYTHON3), ('bin/cmake', CMAKE)):
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)

    def run_script(self, *args, **env):
        mine = {k: v for k, v in os.environ.items() if k != 'GAME'}       # (the script reads it)
        env = dict(mine, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}",
                   CALLS=str(self.root / 'calls.txt'), **env)
        out = subprocess.run(['sh', str(self.root / 'tools' / 'rebuild.sh'), *args], capture_output=True, text=True,
                             env=env)
        return out, (self.root / 'calls.txt').read_text().splitlines()

    def test_every_step_works(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(calls, ['python3 tools/find_funcs.py', 'python3 tools/lift.py', 'python3 tools/lift_drivers.py',
                                 'cmake -S', 'cmake --build'])

    def test_failed_compile_fails(self):
        out, calls = self.run_script(FAIL_COMPILE='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertIn('rebuild.sh: the compile failed', out.stderr)

    def test_failed_lift_stops_it(self):
        out, calls = self.run_script(FAIL_TOOL='lift.py')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(calls[-1], 'python3 tools/lift.py')            # (nothing ran after it)

    def test_sound_drivers_from_the_builds_game(self):
        """The sound drivers come from the game the build is of, as tools/build_all.sh takes them: build/ds2
        took Shattered Lands' (game/ds1/RESOURCE.GFF) unless GAME said otherwise (Codex, #231)."""
        for build, game in (('build/ds1', 'game/ds1'), ('build/ds1o', 'game/ds1'), ('build/ds2', 'game/ds2'),
                            ('build/ds2o', 'game/ds2'), ('build/ct', 'game/ds2')):
            log = self.root / 'args.txt'
            log.unlink(missing_ok=True)
            out, _ = self.run_script(build, ARGS_LOG=str(log))
            self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
            drivers = [line for line in log.read_text().splitlines() if line.startswith('tools/lift_drivers.py')]
            self.assertEqual(drivers, [f'tools/lift_drivers.py {game}/RESOURCE.GFF {build}'], build)
        log.unlink()
        out, _ = self.run_script('build/ds2', ARGS_LOG=str(log), GAME='elsewhere/ds2')   # (GAME still wins)
        self.assertIn('tools/lift_drivers.py elsewhere/ds2/RESOURCE.GFF build/ds2', log.read_text())


if __name__ == '__main__':
    unittest.main()
