"""tools/ci_bundle.sh: the workflow's build, packed for its test machines. It is made from the games, so it must never be
written without a key, and what it leaves out must be only what the tests don't use."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PACKED = ('build/cmake/dsun', 'build/ds2/image.bin', 'game/ds1/DSUN.EXE', 'game/ds2/DSUN.EXE',
          'mod/obsidian-edition/dsloader/launch.py', 'mod/playtest/saves/a.sav')
LEFT_OUT = ('build/cmake/CMakeFiles/a.o', 'mod/.git/HEAD', 'mod/obsidian-edition/docs/a.png', 'mod/playtest/logs/a.md')


@unittest.skipUnless(shutil.which('bash') and shutil.which('zstd') and shutil.which('openssl'), 'needs bash, zstd and openssl')
class Bundle(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='bundle-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for place in ('from', 'to'):
            (self.root / place / 'tools').mkdir(parents=True)
            shutil.copy(REPO / 'tools/ci_bundle.sh', self.root / place / 'tools')
        for name in PACKED + LEFT_OUT:
            f = self.root / 'from' / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text('the contents of ' + name)
        (self.root / 'from/build/cmake/dsun').chmod(0o755)

    def bundle(self, place, *args, key='a secret'):
        env = {k: v for k, v in os.environ.items() if k != 'KEY'}
        return subprocess.run(['bash', str(self.root / place / 'tools/ci_bundle.sh'), *args, str(self.root / 'b.enc')],
                              env=dict(env, KEY=key) if key else env, capture_output=True, text=True)

    def test_there_and_back(self):
        self.assertEqual(self.bundle('from', 'pack').returncode, 0)
        self.assertNotIn(b'the contents of', (self.root / 'b.enc').read_bytes())
        self.assertEqual(self.bundle('to', 'open').returncode, 0)
        for name in PACKED:
            self.assertEqual((self.root / 'to' / name).read_text(), 'the contents of ' + name)
        for name in LEFT_OUT:
            self.assertFalse((self.root / 'to' / name).exists(), name)

    def test_no_key_or_a_wrong_one(self):
        self.assertNotEqual(self.bundle('from', 'pack', key=None).returncode, 0)
        self.assertFalse((self.root / 'b.enc').exists())
        self.assertEqual(self.bundle('from', 'pack').returncode, 0)
        self.assertNotEqual(self.bundle('to', 'open', key='another').returncode, 0)

    def test_a_missing_build_is_not_packed(self):
        (self.root / 'from/build/cmake/dsun').unlink()
        out = self.bundle('from', 'pack')
        self.assertNotEqual(out.returncode, 0)
        self.assertIn('no build/cmake/dsun to pack', out.stderr)


if __name__ == '__main__':
    unittest.main()
