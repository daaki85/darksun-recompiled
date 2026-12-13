"""tools/release_smoke.sh fails when it started no game at all (no game files: the program is a
stand-in made here). $RELEASE_SMOKE_GAMES naming only the mod's games with no MOD given (an empty
variable in the workflow), or a tag it does not know, ran nothing and ended with exit status 0: a
release whose starts were never tried passed. And so did one that started only some of the games it
was asked for by name (ds2 with ds1o and no MOD; a tab or a new line between two tags: Codex's two
reviews of #193)."""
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
        """The script with $RELEASE_SMOKE_GAMES set to GAMES (None: not set) and MOD if given."""
        env = dict(os.environ)
        env.pop('RELEASE_SMOKE_GAMES', None)
        env.pop('GITHUB_STEP_SUMMARY', None)
        if games is not None:
            env['RELEASE_SMOKE_GAMES'] = games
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

    def test_a_game_asked_for_and_not_started_fails_beside_one_that_ran(self):
        """ds2 with the mod's Shattered Lands and no MOD: ds2 ran, ds1o was skipped without a word and
        the script passed, so a release asked to try the mod's game passed without trying it."""
        out = self.run_script('ds2 ds1o')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('Wake of the Ravager: built in', out.stdout)  # (what can start still does)
        self.assertIn('ds1o was asked for and not started: it needs MOD', out.stdout)
        self.assertNotIn('ds2 was asked for', out.stdout)

    def test_an_unknown_tag_beside_a_known_one_fails(self):
        out = self.run_script('ds2 ds3', 'mod')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('Wake of the Ravager: built in', out.stdout)
        self.assertIn('ds3 was asked for and not started: it is none of ds2, ds1o, ds2o', out.stdout)

    def test_a_pattern_is_a_tag_not_a_list_of_files(self):
        (self.root / 'ds2').write_text('a file named as a tag')
        out = self.run_script('ds*')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('ds* was asked for and not started', out.stdout)

    def test_every_game_asked_for_with_the_mod_passes(self):
        out = self.run_script('ds2 ds1o ds2o', 'mod')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        for label in ('Wake of the Ravager: built in', 'Shattered Lands, Obsidian Edition: built in',
                      'Wake of the Ravager, Obsidian Edition: built in'):
            self.assertIn(label, out.stdout)
        self.assertNotIn('asked for', out.stdout)

    def test_the_default_without_the_mod_is_the_sequel_alone(self):
        """No $RELEASE_SMOKE_GAMES (or an empty one) and no MOD: Wake of the Ravager alone, and that
        passes, as before: the mod's two games were not asked for by name."""
        for games in (None, ''):
            out = self.run_script(games)
            self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
            self.assertIn('Wake of the Ravager: built in', out.stdout)
            self.assertNotIn('Obsidian Edition', out.stdout)
            self.assertNotIn('asked for', out.stdout)

    def test_the_default_with_the_mod_is_all_three(self):
        out = self.run_script(None, 'mod')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(out.stdout.count('ran 30 s clean'), 3, out.stdout)

    def test_tabs_and_new_lines_between_the_tags(self):
        """The tags checked and the tags started are the same words. With a tab or a new line between
        two of them every tag passed the check, only the games that stood between spaces were started,
        and the run passed with the others never tried (Codex's second review of #193)."""
        for games in ('ds2 ds1o\tds2o', 'ds2\nds1o ds2o', '\tds2\t\tds1o\nds2o\n'):
            out = self.run_script(games, 'mod')
            self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
            self.assertEqual(out.stdout.count('ran 30 s clean'), 3, (games, out.stdout))
        out = self.run_script('ds2\tds1o')   # (and a game asked for by name is still checked)
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('Wake of the Ravager: built in', out.stdout)
        self.assertIn('ds1o was asked for and not started: it needs MOD', out.stdout)

    def test_a_variable_of_blanks_names_no_game(self):
        """Blanks alone name no game, as an empty variable does: the default set."""
        for games in (' ', '\t', ' \n '):
            out = self.run_script(games)
            self.assertEqual(out.returncode, 0, (games, out.stdout + out.stderr))
            self.assertIn('Wake of the Ravager: built in', out.stdout)
            self.assertNotIn('asked for', out.stdout)
            out = self.run_script(games, 'mod')
            self.assertEqual(out.returncode, 0, (games, out.stdout + out.stderr))
            self.assertEqual(out.stdout.count('ran 30 s clean'), 3, (games, out.stdout))


if __name__ == '__main__':
    unittest.main()
