"""tools/entries.sh names a mod build's lists by the md5 of the mod's helper. With no helper where MOD
says (a wrong folder, a mod not prepared) the md5 came out empty (md5sum's failure hidden by the pipe
into cut): `seed` said there were no saved entries for "ds1o-" and the build went on unseeded, and
`save` put the lists in entries/ds1o-/. Both now stop and name the helper they did not find."""
import hashlib
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


class EntriesSh(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='entries-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'build/ds1o', 'mod/dos', 'entries'):
            (self.root / d).mkdir(parents=True)
        shutil.copy(REPO / 'tools' / 'entries.sh', self.root / 'tools')
        (self.root / 'build' / 'ds1o' / 'misses.txt').write_text('0B123\n')

    def run_script(self, cmd, mod):
        return subprocess.run(['sh', str(self.root / 'tools' / 'entries.sh'), cmd, 'build/ds1o', str(self.root / mod)],
                              capture_output=True, text=True)

    def test_seed_takes_the_lists_of_the_helper_s_md5(self):
        helper = b'the helper of one release'
        (self.root / 'mod' / 'dos' / 'DSCLOG.EXE').write_bytes(helper)
        saved = self.root / 'entries' / f'ds1o-{hashlib.md5(helper).hexdigest()[:8]}'
        saved.mkdir()
        (saved / 'misses.txt').write_text('0C456\n0B123\n')
        out = self.run_script('seed', 'mod')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual((self.root / 'build' / 'ds1o' / 'misses.txt').read_text(), '0C456\n0B123\n')

    def test_seed_without_the_helper_fails(self):
        out = self.run_script('seed', 'no-such-mod')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('DSCLOG.EXE', out.stderr)
        self.assertNotIn('ds1o-)', out.stdout + out.stderr)

    def test_save_without_the_helper_saves_nothing(self):
        out = self.run_script('save', 'no-such-mod')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('DSCLOG.EXE', out.stderr)
        self.assertEqual(list((self.root / 'entries').iterdir()), [])


if __name__ == '__main__':
    unittest.main()
