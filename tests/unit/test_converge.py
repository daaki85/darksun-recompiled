"""tools/converge.sh with its optional arguments left out (no game files: python3, cmake and the
program are stand-ins made here). `shift 4` with three arguments is an error that ends a POSIX shell
(dash, Debian's and Ubuntu's sh) whatever follows it: the script stopped before its first round, with
exit status 2 and nothing said."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


class Converge(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='converge-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'b', 'c', 'g'):
            (self.root / d).mkdir()
        shutil.copy(REPO / 'tools' / 'converge.sh', self.root / 'tools')
        for name, text in (('bin/python3', '#!/bin/sh\necho "$1: done"\n'), ('bin/cmake', '#!/bin/sh\n'),
                           ('c/dsun', '#!/bin/sh\necho "dsun $*" >&2\n')):   # (the run's log: what it was started with)
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)

    def run_script(self, *args):
        env = dict(os.environ, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}")
        out = subprocess.run(['sh', str(self.root / 'tools' / 'converge.sh'), *(str(self.root / d) for d in 'bcg'), *args],
                             capture_output=True, text=True, env=env)
        log = self.root / 'b' / 'converge.log'
        return out, log.read_text() if log.exists() else ''

    def test_seconds_left_out(self):
        out, log = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('round 1: 0 misses', out.stdout)
        self.assertIn('--headless --seconds 45\n', log)

    def test_seconds_and_more_arguments(self):
        out, log = self.run_script('7', '--input', '3:key=ESC')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('--headless --seconds 7 --input 3:key=ESC\n', log)


if __name__ == '__main__':
    unittest.main()
