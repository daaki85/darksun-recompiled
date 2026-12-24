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
    points at the new one; the files are written whole, and a second run is refused."""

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
            text = key + b' (a much longer translation)'
            path = os.path.join(tmp, 'DSUN_STRINGS.TXT')
            with open(path, 'wb') as f:
                f.write(key + b'\t' + text + b'\n')
            game_strings.apply(tmp, path)
            with open(os.path.join(tmp, 'image.bin'), 'rb') as f:   # (Game() reads only an image not yet translated)
                mem = f.read()
            at = old.end
            self.assertEqual(mem[old.dg + at:old.dg + at + len(text) + 1], text + b'\0')
            for _, lin in found:
                self.assertEqual(game_strings.u16(mem, lin), at)
            self.assertFalse(os.path.exists(os.path.join(tmp, 'image.bin.new')))
            with self.assertRaises(game_strings.StringsError):     # (a second run is refused, not moved again)
                game_strings.apply(tmp, path)

    def test_shattered_lands(self):
        self.check('ds1')

    def test_ravager(self):
        self.check('ds2')


class NumbersLeftAlone(unittest.TestCase):
    """A string can sit at the same number as something that is no pointer to it: moving the string
    leaves that number as it was (each here was changed before)."""

    def check(self, tag, strings):
        src = built(tag)
        if not src:
            self.skipTest(f'no build/{tag}')
        g = game_strings.Game(src)
        starts = g.starts()
        for text, numbers, pointers in strings:
            off = game_strings.u16(g.mem, numbers[0])
            self.assertIn(off, g.find(text))
            refs = {lin for _, lin in g.refs(off, starts)[0]}
            for lin in numbers:                           # (the number is there, and isn't taken for a pointer)
                self.assertEqual(game_strings.u16(g.mem, lin), off, text)
                self.assertNotIn(lin, refs, text)
            for lin in pointers:
                self.assertIn(lin, refs, text)

    def test_shattered_lands(self):
        self.check('ds1', [
            (b'Failed to open window\n', [0x0FA5C], []),                 # the video port 3D4h
            (b'Blind', [0x42C8D], [0x402FA]),                            # inside an overlay's stub
            (b'PSIONIC BLAST', [0x34A2C, 0x34E3A, 0xC2374], [0x4068E]),  # ten thousand
        ])

    def test_ravager(self):
        self.check('ds2', [
            (b'LAWFUL GOOD', [0xDC1B9], [0x4999C]),                      # a switch's table in the code
            (b'%c:\\RESOURCE.GFF', [0x393FC, 0x3980A], []),              # ten thousand
        ])


class TheFile(unittest.TestCase):
    """The translation's file as an editor may save it (read_file, unescape): no game build needed."""

    def read(self, data):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'DSUN_STRINGS.TXT')
            with open(path, 'wb') as f:
                f.write(data)
            return game_strings.read_file(path)

    def test_byte_order_mark(self):
        """Notepad's UTF-8 mark at the start: neither an error on a first line of notes nor part of the
        first line's English (which was then never found)."""
        self.assertEqual(self.read(b'\xef\xbb\xbf# notes\nQUIT\tKRAJ\n'), [(2, b'QUIT', b'KRAJ')])
        self.assertEqual(self.read(b'\xef\xbb\xbfQUIT\tKRAJ\n'), [(1, b'QUIT', b'KRAJ')])

    def test_hex_escape_takes_two_hex_digits(self):
        bs = b'\\'
        self.assertEqual(game_strings.unescape(bs + b'x41B'), b'AB')
        for odd in (b'x4 A', b'x+fA', b'x-1A', b'x 4A', b'x4'):  # (not two hex digits: kept as written)
            self.assertEqual(game_strings.unescape(bs + odd), bs + odd, odd)


if __name__ == '__main__':
    unittest.main()
