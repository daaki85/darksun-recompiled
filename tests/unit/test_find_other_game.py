"""tools/find_other_game.py: the picker asks for a missing game only when the mod's Loader wouldn't find it either."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[2] / 'tools' / 'find_other_game.py'
BOTH = "SL, WOTR = 'sl', 'wotr'\ndef find(game, beside): return {'sl': None, 'wotr': beside + '/wotr'}[game]\n"   # (only Wake is found)


class FindOtherGame(unittest.TestCase):
    def ask(self, played, **files):
        with tempfile.TemporaryDirectory() as mod:
            loader = Path(mod) / 'dsloader'
            loader.mkdir()
            (loader / '__init__.py').write_text('')
            for name, text in files.items():
                (loader / f'{name}.py').write_text(text)
            r = subprocess.run([sys.executable, str(TOOL), mod, played], capture_output=True, text=True, timeout=60)
            self.assertFalse(list(Path(mod).rglob('__pycache__')))      # (the mod's folder is left as it was)
            return r.returncode

    def test_the_loaders_answer(self):
        mod = {'bothgames': BOTH, 'ravager': "def is_wotr_dir(folder): return folder == '/rav'\n"}
        self.assertEqual(self.ask('/sl', **mod), 0)
        self.assertEqual(self.ask('/rav', **mod), 3)

    def test_a_mod_that_cannot_say_starts_its_loader(self):
        self.assertEqual(self.ask('/sl'), 0)                            # (an old one, without bothgames.py)
        self.assertEqual(self.ask('/sl', bothgames='raise OSError', ravager=''), 0)


if __name__ == '__main__':
    unittest.main()
