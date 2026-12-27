"""tests/unit_tests.py, and the workflow's use of it: every module of tests/unit runs in the checks, on one machine or the other."""
import contextlib
import io
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tests'))
import unit_tests  # noqa: E402

GOOD = 'import unittest\nclass A(unittest.TestCase):\n    def test_a(self): pass\n    @unittest.skip("no")\n    def test_b(self): pass\n'
BAD = 'import unittest\nclass A(unittest.TestCase):\n    def test_a(self): self.fail("wrong here")\n    def test_b(self): pass\n'


class UnitTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        for name, text in (('test_of_good', GOOD), ('test_of_bad', BAD), ('test_of_none', 'import unittest\n')):
            Path(tmp.name, name + '.py').write_text(text)
            self.addCleanup(sys.modules.pop, name, None)
        for patch in (mock.patch.object(unit_tests, 'UNIT', Path(tmp.name)), mock.patch.object(sys, 'path', list(sys.path))):
            patch.start()
            self.addCleanup(patch.stop)

    def run_it(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            try:
                code = unit_tests.main(args)
            except SystemExit as e:
                code = e.code
        return code, out.getvalue()

    @unittest.skipUnless(sys.platform == 'linux', 'its processes start as this one stands')
    def test_side_by_side(self):
        code, out = self.run_it('-j', '2', 'test_of_good')
        self.assertEqual(code, 0, out)
        self.assertIn('Ran 2 tests, 1 skipped, 0 failed', out)
        code, out = self.run_it('-j', '2', 'test_of_bad', 'test_of_good')
        self.assertEqual(code, 1, out)
        self.assertIn('wrong here', out)
        self.assertIn('Ran 4 tests, 1 skipped, 1 failed', out)

    def test_one_after_the_other(self):
        self.assertEqual(self.run_it('--but', 'test_of_bad')[0], 0)
        self.assertEqual(self.run_it()[0], 1)

    def test_nothing_run_is_no_success(self):
        for args in (('test_of_none',), ('test_gone',), ('--but', 'test_gone'), ('test_of_good', '--but', 'test_of_good')):
            self.assertEqual(self.run_it(*args)[0], 2, args)


class Workflow(unittest.TestCase):
    def test_what_one_machine_leaves_out_another_runs(self):
        text = (REPO / '.github/workflows/build.yml').read_text(encoding='utf-8')
        runs = [line.split() for line in re.findall(r'python3 tests/unit_tests\.py(.*)', text)]
        left_out = {name for args in runs for flag, name in zip(args, args[1:]) if flag == '--but'}
        alone = {name for args in runs if '--but' not in args for name in args if name.startswith('test_')}
        self.assertTrue(left_out)
        self.assertEqual(left_out, alone)


if __name__ == '__main__':
    unittest.main()
