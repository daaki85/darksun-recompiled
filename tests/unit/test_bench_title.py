"""tools/bench_title.sh fails when the run it timed did not end well (no game files: the program is
a stand-in made here, which prints the runtime's poll lines). The run's exit status was thrown away
("|| true") and the polls of seconds 18 to 24 were all the script asked for: a game that fell over
after them, or as it ended, got its line of polls and exit status 0. For a module built with TinyCC
that line is the workflow's only start check."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]

# The program's stand-in: `--build-only` builds nothing and ends with $BUILD_RC; a run prints $POLLS
# of the lines DS_TRACE_MOUSE gives (one a second) and ends with $RUN_RC.
DSUN = '''#!/bin/sh
case " $* " in *" --build-only "*) echo "the build's words"; exit ${BUILD_RC:-0} ;; esac
i=0
while [ $i -lt ${POLLS:-28} ]; do
  echo "[mouse] 5000 tick polls in the last second (cs:ip 1234:5678 in_irq 0 IF 1)" >&2
  i=$((i + 1))
done
echo "the run's last words" >&2
exit ${RUN_RC:-0}
'''


class BenchTitle(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='bench-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.dsun = self.root / 'dsun'
        self.dsun.write_text(DSUN)
        self.dsun.chmod(0o755)
        self.summary = self.root / 'summary.md'
        self.tmp = self.root / 'tmp'
        self.tmp.mkdir()

    def run_script(self, *args, **env):
        """The script on the stand-in, labelled "here", its summary line in self.summary. Whatever
        the end, it keeps nothing: its temporary folder is gone."""
        env = {**os.environ, 'GITHUB_STEP_SUMMARY': str(self.summary), 'TMPDIR': str(self.tmp), **env}
        out = subprocess.run(['sh', str(REPO / 'tools' / 'bench_title.sh'), str(self.dsun), 'game', 'here', *args],
                             cwd=self.root, capture_output=True, text=True, env=env)
        self.assertEqual(list(self.tmp.iterdir()), [], out.stdout + out.stderr)
        return out

    def test_a_clean_run_is_one_line(self):
        out = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertRegex(out.stdout, r'\Ahere: built in \d+ s, 5000 polls/s on the title screen\n\Z')
        self.assertEqual(self.summary.read_text(), '- ' + out.stdout)

    def test_a_run_that_ends_badly_fails(self):
        """Every poll of the seconds it averages and then exit status 3 (a fault as the run ended), or
        the polls of three of those seconds and a crash: the script passed both."""
        for polls, rc in (('28', '3'), ('20', '139')):
            with self.subTest(polls=polls, rc=rc):
                self.summary.write_text('')
                out = self.run_script(POLLS=polls, RUN_RC=rc)
                self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
                self.assertRegex(out.stdout, r'\nhere: built in \d+ s, 5000 polls/s on the title screen, '
                                             rf'then FAILED \(exit {rc}\)\n\Z')
                self.assertIn("the run's last words", out.stdout)   # (what the run said, for the reader)
                self.assertEqual(self.summary.read_text(), '- ' + out.stdout.splitlines()[-1] + '\n')

    def test_no_title_screen_fails(self):
        out = self.run_script(POLLS='5')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertRegex(out.stdout, r'\nhere: built in \d+ s, 0 polls/s on the title screen\n\Z')
        self.assertIn("the run's last words", out.stdout)

    def test_a_failed_build_fails_with_its_words(self):
        out = self.run_script(BUILD_RC='1')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertEqual(out.stdout, "the build's words\n")

    def test_reuse_times_the_module_there_is(self):
        out = self.run_script('--reuse', BUILD_RC='1')   # (a build would fail: none is made)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(out.stdout, 'here: existing module, 5000 polls/s on the title screen\n')


if __name__ == '__main__':
    unittest.main()
