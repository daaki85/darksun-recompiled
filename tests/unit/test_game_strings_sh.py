"""tools/game_strings.sh finds a translation's DSUN_STRINGS.TXT in the game's folder, in any case (no
game files: python3 is a stand-in made here, the folder a temporary one). With two of them (a
case-sensitive file system) it took the one `find` listed first, as the player's builder did
(tools/build_game.py's find); and with a folder that could not be searched it threw find's message
away and let the build go on without the translation."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = '#!/bin/sh\necho "python3 $*" >> "$CALLS"\n'


class GameStringsSh(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='gamestrings-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('bin', 'game', 'build'):
            (self.root / d).mkdir()
        (self.root / 'bin' / 'python3').write_text(PYTHON3)
        (self.root / 'bin' / 'python3').chmod(0o755)
        (self.root / 'game' / 'DSUN.EXE').write_bytes(b'')

    def run_script(self, game='game'):
        env = dict(os.environ, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}", CALLS=str(self.root / 'calls.txt'))
        out = subprocess.run(['sh', str(REPO / 'tools' / 'game_strings.sh'), 'build', game], cwd=self.root,
                             capture_output=True, text=True, env=env)
        calls = self.root / 'calls.txt'
        return out, calls.read_text().splitlines() if calls.exists() else []

    def test_no_translation_is_no_step(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(calls, [])

    def test_the_translation_in_any_case(self):
        (self.root / 'game' / 'Dsun_Strings.txt').write_text('a translation\n')
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(calls, ['python3 tools/game_strings.py build game/Dsun_Strings.txt'])

    def test_two_translations_stop_the_build(self):
        for name in ('DSUN_STRINGS.TXT', 'dsun_strings.txt'):
            (self.root / 'game' / name).write_text(f'{name}\n')
        if len(list((self.root / 'game').iterdir())) != 3:
            self.skipTest('this file system holds a name in one case only')
        out, calls = self.run_script()
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('game/DSUN_STRINGS.TXT', out.stderr)
        self.assertIn('game/dsun_strings.txt', out.stderr)
        self.assertEqual(calls, [])

    def test_a_folder_that_is_not_there_is_an_error(self):
        out, calls = self.run_script('no-such-game')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('no-such-game', out.stderr)


if __name__ == '__main__':
    unittest.main()
