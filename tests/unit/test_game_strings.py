"""tools/game_strings.py on a built game (build/ds1, build/ds2: tools/build_all.sh; skipped without).

python3 -m unittest discover tests/unit"""
import os
import shutil
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

import game_strings  # noqa: E402

FILES = ('image.bin', 'layout.json', 'functions.json')


def built(tag):
    b = os.path.join(ROOT, 'build', tag)
    return all(os.path.isfile(os.path.join(b, f)) for f in FILES) and b


class EachStringOnce(unittest.TestCase):
    """A line is looked up in the game as it was: a translation that is another line's English
    (QUIT -> NO, then NO -> X) is not translated again, in either order."""

    def run_file(self, src, lines):
        with tempfile.TemporaryDirectory() as tmp:
            for f in FILES:
                shutil.copy(os.path.join(src, f), tmp)
            path = os.path.join(tmp, 'DSUN_STRINGS.TXT')
            with open(path, 'wb') as f:
                f.write(b''.join(a + b'\t' + b + b'\n' for a, b in lines))
            g = game_strings.Game(tmp)
            before = {k: g.find(k) for k, _ in lines}
            game_strings.apply(tmp, path)
            after = game_strings.Game(tmp)
            return before, after

    def check(self, tag):
        src = built(tag)
        if not src:
            self.skipTest(f'no build/{tag}')
        for lines in ([(b'QUIT', b'NO'), (b'NO', b'X')], [(b'NO', b'X'), (b'QUIT', b'NO')]):
            before, g = self.run_file(src, lines)
            self.assertTrue(before[b'QUIT'] and before[b'NO'])
            for off in before[b'QUIT']:
                self.assertEqual(bytes(g.mem[g.dg + off:g.dg + off + 3]), b'NO\0', lines)
            for off in before[b'NO']:
                self.assertEqual(bytes(g.mem[g.dg + off:g.dg + off + 2]), b'X\0', lines)

    def test_shattered_lands(self):
        self.check('ds1')

    def test_ravager(self):
        self.check('ds2')


if __name__ == '__main__':
    unittest.main()
