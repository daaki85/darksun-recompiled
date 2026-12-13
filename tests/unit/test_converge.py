"""tools/converge.sh with its optional arguments left out (no game files: python3, cmake and the
program are stand-ins made here). `shift 4` with three arguments is an error that ends a POSIX shell
(dash, Debian's and Ubuntu's sh) whatever follows it: the script stopped before its first round, with
exit status 2 and nothing said.

And a round whose finder, lifter or compile fails: their output went through `| head -1`, `| cut` and
`| grep ... || true`, which hid the exit status, so the round ran the program of the build before, found
its misses again ("no new address") and the script ended as if the build had converged.

And a run that fails (Codex's review of #194): its exit status was thrown away (`|| true`), and a program
that could not start, or fell over where no entry was missing, has no miss in its log either: "no new
address", exit status 0, as a converged list. So had six rounds that each found a new address."""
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
DSUN = """#!/bin/sh
# the program: its log says what it was started with. Each of its first $RUN_FINDS runs finds a new address
# as the program does (a line in the log, the address added to the build's misses.txt). It ends with
# $RUN_EXIT: one code for every run, or one a run ("139 0": the first falls over, the second ends well).
echo "dsun $*" >&2
here=$(dirname "$0")/..
n=$(( $(cat "$here/runs" 2>/dev/null || echo 0) + 1 )); echo $n > "$here/runs"
if [ $n -le ${RUN_FINDS:-0} ]; then
  at=$(printf '%05X' $((0x10000 + n)))
  echo $at >> "$here/b/misses.txt"
  echo "[dispatch] no function at $at (ds=1234 ss:sp=2345:FFF0)" >&2
  echo "[dispatch] 1 new address(es) for the next build -> b/misses.txt" >&2
fi
set -- ${RUN_EXIT:-0}
[ $n -ge $# ] || shift $(($# - n > 0 ? n - 1 : 0))
[ $n -lt $# ] || shift $(($# - 1))
exit $1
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
                           ('c/dsun', DSUN)):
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

    def runs(self):
        return int((self.root / 'runs').read_text())

    def test_a_failed_run_is_not_a_clean_round(self):
        """The program ends with 7 and finds nothing (it could not start, say): not a converged list."""
        out, log = self.run_script(RUN_EXIT='7')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('round 1: 0 misses; no new address', out.stdout)
        self.assertIn('converge.sh: round 1 found no new address, but its run ended with exit code 7, not 0', out.stderr)
        self.assertEqual(self.runs(), 1)

    def test_a_failed_run_that_found_an_address_goes_on(self):
        """A run that falls over at an address it found is a round as any: the next one has the address."""
        out, log = self.run_script(RUN_FINDS='1', RUN_EXIT='139 0')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('round 1: 1 misses; 1 new address', out.stdout)
        self.assertIn('round 2: 0 misses; no new address', out.stdout)
        self.assertEqual(self.runs(), 2)

    def test_a_program_that_ends_with_a_code_of_its_own(self):
        """The transfer utility ends by itself with 211, which the program passes on: EXIT names it. Then
        any other end, 0 too (stopped at the time limit before it was done), is no clean round."""
        out, log = self.run_script(RUN_EXIT='211', EXIT='211')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('round 1: 0 misses; no new address', out.stdout)
        out, log = self.run_script(RUN_EXIT='211')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('ended with exit code 211, not 0', out.stderr)
        out, log = self.run_script(RUN_EXIT='0', EXIT='211')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('ended with exit code 0, not 211', out.stderr)

    def test_rounds_that_all_found_an_address_are_not_converged(self):
        """Every round found a new address, the last one too: the list has not converged (exit status 2)."""
        out, log = self.run_script(RUN_FINDS='99')
        self.assertEqual(out.returncode, 2, out.stdout + out.stderr)
        self.assertIn('round 6: 1 misses; 1 new address', out.stdout)
        self.assertIn('converge.sh: each of the 6 rounds found a new address: not converged yet', out.stderr)
        self.assertEqual(self.runs(), 6)
        (self.root / 'runs').unlink()
        out, log = self.run_script(RUN_FINDS='99', ROUNDS='2')            # (ROUNDS: how many rounds at most)
        self.assertEqual(out.returncode, 2, out.stdout + out.stderr)
        self.assertIn('converge.sh: each of the 2 rounds found a new address: not converged yet', out.stderr)
        self.assertEqual(self.runs(), 2)
        (self.root / 'runs').unlink()
        out, log = self.run_script(RUN_FINDS='1', ROUNDS='2')             # (the second round finds none: converged)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)

    def test_a_checksum_that_fails_is_not_no_new_address(self):
        """Whether a run added to the list was told by `md5sum ... 2>/dev/null | cut`: with no md5sum on the
        machine, or one that fails, both checksums were empty strings, "the same", and the first round
        was the last whatever it found (Codex's review of #197). The list is read with POSIX's cksum now,
        and a list that is there and cannot be read stops the script."""
        (self.root / 'bin' / 'md5sum').write_text('#!/bin/sh\nexit 1\n')
        (self.root / 'bin' / 'md5sum').chmod(0o755)
        out, log = self.run_script(RUN_FINDS='99', ROUNDS='2')
        self.assertEqual(out.returncode, 2, out.stdout + out.stderr)       # (both rounds ran: each found one)
        self.assertEqual(self.runs(), 2)
        self.assertEqual((self.root / 'b' / 'misses.txt').read_text().split(), ['10001', '10002'])
        (self.root / 'runs').unlink()
        (self.root / 'bin' / 'cksum').write_text('#!/bin/sh\necho "cksum: boom" >&2\nexit 1\n')
        (self.root / 'bin' / 'cksum').chmod(0o755)
        out, log = self.run_script(RUN_FINDS='99', ROUNDS='2')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('converge.sh: cannot read', out.stderr)
        self.assertNotIn('round 1:', out.stdout)                           # (stopped before a run: the list is there)

    def test_a_first_round_with_no_list_yet(self):
        """A build's first round has no misses.txt: that is a list with nothing in it, not a failure, and a
        run that adds none to it has converged; one that writes the first address has not."""
        self.assertFalse((self.root / 'b' / 'misses.txt').exists())
        out, log = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(self.runs(), 1)
        (self.root / 'runs').unlink()
        out, log = self.run_script(RUN_FINDS='1')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('round 2: 0 misses; no new address', out.stdout)
        self.assertEqual(self.runs(), 2)


if __name__ == '__main__':
    unittest.main()
