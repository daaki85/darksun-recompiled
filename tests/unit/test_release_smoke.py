"""tools/release_smoke.sh fails when it started no game at all (no game files: the program is a
stand-in made here). $RELEASE_SMOKE_GAMES naming only the mod's games with no MOD given (an empty
variable in the workflow), or a tag it does not know, ran nothing and ended with exit status 0: a
release whose starts were never tried passed."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


class ReleaseSmoke(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='smoke-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.dsun = self.root / 'dsun'
        self.dsun.write_text('#!/bin/sh\necho "started: $*"\n')
        self.dsun.chmod(0o755)

    def run_script(self, games, *mod):
        env = dict(os.environ, RELEASE_SMOKE_GAMES=games)
        env.pop('GITHUB_STEP_SUMMARY', None)
        return subprocess.run(['sh', str(REPO / 'tools' / 'release_smoke.sh'), str(self.dsun), 'sl', 'rav', *mod],
                              cwd=self.root, capture_output=True, text=True, env=env)

    def test_a_clean_start_passes(self):
        out = self.run_script('ds2')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('Wake of the Ravager: built in', out.stdout)
        self.assertIn('ran 30 s clean', out.stdout)

    def test_the_mods_game_without_the_mod_fails(self):
        out = self.run_script('ds1o')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('no game was started', out.stdout)

    def test_unknown_tag_fails(self):
        out = self.run_script('ds3', 'mod')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('no game was started', out.stdout)


if __name__ == '__main__':
    unittest.main()
