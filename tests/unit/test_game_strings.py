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


class LongerStringMoved(unittest.TestCase):
    """A translation longer than the English goes past the BSS, and what pointed at the old place
    points at the new one; nothing outside conventional memory is touched."""

    def check(self, tag):
        src = built(tag)
        if not src:
            self.skipTest(f'no build/{tag}')
        with tempfile.TemporaryDirectory() as tmp:
            for f in FILES:
                shutil.copy(os.path.join(src, f), tmp)
            old = game_strings.Game(tmp)
            starts = old.starts()
            key = next(k for k in (b'QUIT', b'SAVE', b'LOAD', b'CANCEL')
                       if any(old.refs(o, starts)[0] for o in old.find(k)))
            off = next(o for o in old.find(key) if old.refs(o, starts)[0])
            found = old.refs(off, starts)[0]
            self.assertTrue(all(game_strings.GAME_MEMORY_START <= lin < game_strings.GAME_MEMORY_END
                                for _, lin in found))
            text = key + b' (a much longer translation)'
            path = os.path.join(tmp, 'DSUN_STRINGS.TXT')
            with open(path, 'wb') as f:
                f.write(key + b'\t' + text + b'\n')
            before = bytes(old.mem)
            game_strings.apply(tmp, path)
            new = game_strings.Game(tmp)
            at = old.end
            self.assertEqual(bytes(new.mem[new.dg + at:new.dg + at + len(text) + 1]), text + b'\0')
            for _, lin in found:
                self.assertEqual(game_strings.u16(new.mem, lin), at)
            self.assertEqual(bytes(new.mem[game_strings.GAME_MEMORY_END:]), before[game_strings.GAME_MEMORY_END:])
            self.assertFalse(os.path.exists(os.path.join(tmp, 'image.bin.new')))
            with self.assertRaises(game_strings.StringsError):     # (a second run is refused, not moved again)
                game_strings.apply(tmp, path)

    def test_shattered_lands(self):
        self.check('ds1')

    def test_ravager(self):
        self.check('ds2')


if __name__ == '__main__':
    unittest.main()
