"""tools/unpack_installer.py with a stand-in for innoextract (no game file here), and the program's boxes for it.
The real installers are unpacked by CI's Windows and Linux jobs, which have them."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[2]
# "Reads" an installer that is a text file: a line "SIZE NAME" for each file it holds.
STAND_IN = f'''#!{sys.executable}
import os, sys
args = sys.argv[1:]
lines = open(args[-1]).read().splitlines()
if lines[:1] != ['inno']:
    sys.exit(2)
if '--list' in args:
    print('\\n'.join(lines[1:]))
    sys.exit()
out = args[args.index('--output-dir') + 1]
for line in lines[1:]:
    size, name = line.split(' ', 1)
    if name == 'BROKEN':
        sys.exit(1)
    path = os.path.join(out, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.truncate(int(size))
'''
SL, WAKE = 611408, 634416
GOG = [f'{SL} DSUN.EXE', '5 GPLDATA.GFF', '7 __support/save/CHARSAVE.GFF', '9 __support/save/GPLDATA.GFF',
       '3 __support/app/dosbox.conf', '1 tmp/setup.bmp', '1 app/unins.dat', '1 commonappdata/x']


@unittest.skipUnless(os.name == 'posix', 'the stand-in is a script')
class Unpack(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='unpack-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('r/builder/tools', 'r/builder/innoextract', 'place'):
            (self.root / d).mkdir(parents=True)
        self.tool = self.root / 'r/builder/tools/unpack_installer.py'
        shutil.copy(REPO / 'tools/unpack_installer.py', self.tool)
        stand_in = self.root / 'r/builder/innoextract/innoextract'
        stand_in.write_text(STAND_IN)
        stand_in.chmod(0o755)
        self.into = self.root / 'place/The game'

    def installer(self, lines, head='inno'):
        path = self.root / "setup it's.exe"
        path.write_text('\n'.join([head, *lines]) + '\n')
        return path

    def run_tool(self, *args):
        return subprocess.run([sys.executable, str(self.tool), *map(str, args)], capture_output=True, text=True, timeout=30)

    def left(self):
        return sorted(p.name for p in (self.root / 'place').iterdir())

    def test_which(self):
        for want, lines, head in ((10, GOG, 'inno'), (11, [f'{WAKE} app/dsun.exe'], 'inno'), (21, ['5 DSUN.EXE'], 'inno'),
                                  (20, [], 'a text file')):
            self.assertEqual(self.run_tool(self.installer(lines, head), '--which').returncode, want)

    def test_the_game_as_gogs_installer_leaves_it(self):
        out = self.run_tool(self.installer(GOG), '--into', self.into, '--progress-pipe', '--no-pause')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertRegex(out.stdout, r'(?m)^0% \| step 1 of 2: ')
        self.assertRegex(out.stdout, r'(?m)^100% \| step 2 of 2: ')
        self.assertEqual(self.left(), ['The game'])
        self.assertEqual(sorted(p.name for p in self.into.iterdir()),
                         ['CHARSAVE.GFF', 'DSUN.EXE', 'GPLDATA.GFF', '__support', 'dosbox.conf'])
        self.assertEqual((self.into / 'GPLDATA.GFF').stat().st_size, 5)    # (the game's, not the save folder's)

    def test_a_game_further_in(self):
        out = self.run_tool(self.installer([f'{WAKE} app/DSUN.EXE', '1 app/A.GFF']), '--into', self.into)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(self.left(), ['The game'])
        self.assertEqual(sorted(p.name for p in self.into.iterdir()), ['A.GFF', 'DSUN.EXE'])

    def test_a_fault_leaves_nothing(self):
        for lines, head, words in ((GOG + ['1 BROKEN'], 'inno', "can't be read"), (['5 DSUN.EXE'], 'inno', 'neither'),
                                   ([], 'text', "isn't an installer"), (GOG + [f'{1 << 60} BIG'], 'inno', 'of room there')):
            out = self.run_tool(self.installer(lines, head), '--into', self.into)
            self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
            self.assertRegex(out.stdout.splitlines()[-1], f'^The unpacking stopped: .*{words}')
            self.assertEqual(self.left(), [])

    def test_a_folder_with_something_in_it_is_left_alone(self):
        self.into.mkdir()
        (self.into / 'my save').write_text('x')
        out = self.run_tool(self.installer(GOG), '--into', self.into)
        self.assertEqual(out.returncode, 1)
        self.assertIn('already there', out.stdout)
        self.assertEqual([p.name for p in self.into.iterdir()], ['my save'])
        (self.into / 'my save').unlink()                                # (an empty one is as good as none)
        self.assertEqual(self.run_tool(self.installer(GOG), '--into', self.into).returncode, 0)

    def test_no_innoextract(self):
        shutil.rmtree(self.root / 'r/builder/innoextract')
        env = dict(os.environ, PATH=str(self.root))
        out = subprocess.run([sys.executable, str(self.tool), str(self.installer(GOG)), '--which'], env=env)
        self.assertEqual(out.returncode, 22)


if __name__ == '__main__':
    unittest.main()
