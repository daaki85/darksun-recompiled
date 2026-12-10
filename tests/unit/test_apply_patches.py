"""tools/apply_patches.sh on a clean, an already patched and a conflicting pcrecomp checkout (issue
#181): only the conflict fails, and it says which patch."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PATCH = """--- a/lift.py
+++ b/lift.py
@@ -1,3 +1,3 @@
 first
-imul = narrow
+imul = sign_extend(narrow)
 last
"""


@unittest.skipUnless(shutil.which('git'), 'needs git')
class ApplyPatches(unittest.TestCase):
    def tree(self, lift, init=True):
        root = Path(tempfile.mkdtemp(prefix='patches-'))
        self.addCleanup(shutil.rmtree, root, True)
        (root / 'tools').mkdir()
        shutil.copy(REPO / 'tools' / 'apply_patches.sh', root / 'tools')
        (root / 'patches' / 'pcrecomp').mkdir(parents=True)
        (root / 'patches' / 'pcrecomp' / '0001-imul.patch').write_text(PATCH)
        sub = root / 'third_party' / 'pcrecomp'
        sub.mkdir(parents=True)
        subprocess.run(['git', 'init', '-q'], cwd=sub if init else root, check=True)
        if init:
            (sub / 'lift.py').write_text(lift)
        return root, sub

    def run_script(self, root):
        return subprocess.run(['sh', str(root / 'tools' / 'apply_patches.sh')], capture_output=True, text=True)

    def test_clean_tree(self):
        root, sub = self.tree('first\nimul = narrow\nlast\n')
        out = self.run_script(root)
        self.assertEqual(out.returncode, 0, out.stderr)
        self.assertIn('applied 0001-imul.patch', out.stdout)
        self.assertIn('sign_extend', (sub / 'lift.py').read_text())

    def test_already_applied(self):
        root, sub = self.tree('first\nimul = sign_extend(narrow)\nlast\n')
        out = self.run_script(root)
        self.assertEqual(out.returncode, 0, out.stderr)
        self.assertIn('already applied: 0001-imul.patch', out.stdout)

    def test_conflict_fails(self):
        root, sub = self.tree('first\nimul = something_else\nlast\n')
        out = self.run_script(root)
        self.assertEqual(out.returncode, 1)
        self.assertIn('0001-imul.patch conflicts', out.stderr)
        self.assertEqual((sub / 'lift.py').read_text(), 'first\nimul = something_else\nlast\n')

    def test_submodule_not_checked_out_fails(self):
        """An empty third_party/pcrecomp inside the repository: an error, not a patch "applied" to nothing."""
        root, sub = self.tree('', init=False)
        out = self.run_script(root)
        self.assertEqual(out.returncode, 1)
        self.assertIn('not checked out', out.stderr)
        self.assertEqual(list(sub.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
