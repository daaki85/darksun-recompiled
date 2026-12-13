"""tools/ci_mod.sh picks the mod's newest commit whose helpers have saved entry lists: the tip itself
when a later commit changed only the Loader (issue #180), else the newest helper change that has them."""
import hashlib
import shutil
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def git(cwd, *args):
    return subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t', *args], cwd=cwd, check=True,
                          capture_output=True, text=True).stdout.strip()


@unittest.skipUnless(shutil.which('git'), 'needs git')
class CiMod(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='cimod-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        (self.root / 'tools').mkdir()
        shutil.copy(REPO / 'tools' / 'ci_mod.sh', self.root / 'tools')
        self.mod = self.root / 'mod'
        (self.mod / 'obsidian-edition' / 'dos').mkdir(parents=True)
        git(self.mod, 'init', '-q', '-b', 'obsidian-edition')

    def commit(self, files, message):
        for name, data in files.items():
            (self.mod / 'obsidian-edition' / name).write_bytes(data)
        git(self.mod, 'add', '-A')
        git(self.mod, 'commit', '-q', '-m', message)
        return git(self.mod, 'rev-parse', '--short', 'HEAD')

    def lists(self, sl, rav):
        for tag, data in (('ds1o', sl), ('ds2o', rav)):
            (self.root / 'entries' / f'{tag}-{hashlib.md5(data).hexdigest()[:8]}').mkdir(parents=True)

    def run_script(self, mod=None):
        mod = mod or self.mod
        env = {k: v for k, v in os.environ.items() if k != 'CI_MOD_COMMIT'}  # (the workflow's, set for a stacked PR: not these repositories')
        out = subprocess.run(['sh', str(self.root / 'tools' / 'ci_mod.sh'), str(mod)],
                             capture_output=True, text=True, env=env)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        return out.stdout, git(mod, 'rev-parse', '--short', 'HEAD')

    def test_loader_only_tip_is_played(self):
        self.commit({'dos/DSCLOG.EXE': b'sl1', 'dos/DSCLOG2.EXE': b'rav1'}, 'helpers')
        self.lists(b'sl1', b'rav1')
        tip = self.commit({'loader.py': b'print(1)'}, 'a Loader change only')
        git(self.mod, 'checkout', '-q', '--detach', 'HEAD~1')   # (a run before left it on the older commit)
        out, head = self.run_script()
        self.assertEqual(head, tip)
        self.assertIn(f'the mod at {tip}', out)
        self.assertNotIn('::warning::', out)

    def test_new_helpers_without_lists_fall_back(self):
        listed = self.commit({'dos/DSCLOG.EXE': b'sl1', 'dos/DSCLOG2.EXE': b'rav1'}, 'helpers')
        self.lists(b'sl1', b'rav1')
        self.commit({'loader.py': b'print(1)'}, 'a Loader change')
        tip = self.commit({'dos/DSCLOG.EXE': b'sl2'}, 'a new helper, not converged yet')
        out, head = self.run_script()
        self.assertEqual(head, listed)
        self.assertIn(f'the mod at {listed}', out)
        self.assertIn(f'::warning::the mod\'s newest helpers ({tip}', out)

    def test_existing_clone_is_fetched(self):
        """A clone a run before left in OUT_DIR: the repository's newer commits are fetched before the choice."""
        self.commit({'dos/DSCLOG.EXE': b'sl1', 'dos/DSCLOG2.EXE': b'rav1'}, 'helpers')
        self.lists(b'sl1', b'rav1')
        clone = self.root / 'clone'
        git(self.root, 'clone', '-q', str(self.mod), str(clone))
        tip = self.commit({'loader.py': b'print(1)'}, 'a Loader change after the clone was made')
        out, head = self.run_script(clone)
        self.assertEqual(head, tip)
        self.assertIn(f'the mod at {tip}', out)


if __name__ == '__main__':
    unittest.main()
