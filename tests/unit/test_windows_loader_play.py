"""tests/windows_loader_play.py's verdict takes the game's own exit code (issue #187): a game that ends with
a nonzero code after the party file was read fails the check, even with no crash line in dsun.log. Run
against a stand-in Loader (its launch, widesheet and play), no game or program needed."""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / 'tests' / 'windows_loader_play.py'

LAUNCH = '''import os, subprocess, sys
RECOMPILED_NOW = None
def update_settings(d): pass
def release_game(): pass
def recompiled_command(program, game_dir, build_only=False): return [sys.executable, "-c", "pass"]
def launch(target, title, build_only=False):
    code = 0 if build_only else int(os.environ["GAME_EXIT"])
    return subprocess.Popen([sys.executable, "-c", "raise SystemExit(%d)" % code]), None
'''
PLAY = '''import os, tempfile
from . import launch, widesheet
def main(argv):
    widesheet._session = tempfile.TemporaryDirectory()
    with open(os.path.join(widesheet._session.name, "party"), "wb") as f:
        f.write(bytes(4 + 4 * 521) + bytes([0x80]) * 8)
    widesheet.publish(None)
    game, _ = launch.launch("x", "Play")
    game.wait()
'''


class GameExitCode(unittest.TestCase):
    def run_check(self, game_exit):
        root = Path(tempfile.mkdtemp(prefix='loader-play-'))
        self.addCleanup(__import__('shutil').rmtree, root, True)
        package = root / 'mod' / 'dsloader'
        package.mkdir(parents=True)
        (package / '__init__.py').write_text('')
        (package / 'launch.py').write_text(LAUNCH)
        (package / 'widesheet.py').write_text('_session = None\ndef publish(log): pass\n')
        (package / '__main__.py').write_text(PLAY)
        for folder in ('sl', 'rav', 'bin'):
            (root / folder).mkdir()
        (root / 'bin' / 'dsun.exe').write_bytes(b'')
        run = subprocess.run([sys.executable, str(SCRIPT), '--game', 'sl', '--mod', str(root / 'mod'),
                              '--sl-dir', str(root / 'sl'), '--rav-dir', str(root / 'rav'),
                              '--dsun', str(root / 'bin' / 'dsun.exe'), '--out', str(root / 'out'),
                              '--no-party-check'], capture_output=True, text=True, timeout=120,
                             env=dict(os.environ, GAME_EXIT=str(game_exit)), cwd=root)
        return run.returncode, run.stdout + run.stderr

    def test_a_clean_exit_passes(self):
        code, out = self.run_check(0)
        self.assertEqual(code, 0, out)

    def test_a_nonzero_exit_fails(self):
        code, out = self.run_check(42)
        self.assertEqual(code, 1, out)
        self.assertIn('the game ended with exit code 42', out)


if __name__ == '__main__':
    unittest.main()
