"""tools/stage_release_builder.sh stages the player-side builder from the files git tracks (no game
files: a small stand-in for the repository is made here). Its two lists came from `git ls-files ... |
while read`, whose exit status is the loop's: with git failing (not a git checkout, no git, a checkout
git refuses as someone else's, as in a CI container) nothing was copied and the script ended with exit
status 0, so a release could be packed with a builder that has no tools and no entry lists in it."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
FILES = ('README.md', 'docs/PLAYING.md', 'docs/START-HERE.txt', 'LICENSE', 'third_party/nuked-opl3/LICENSE', 'third_party/licenses/SDL2.txt',
         'third_party/licenses/stb_vorbis.txt', 'third_party/spleen/LICENSE',
         'tools/build_game.py', 'tools/lift.py', 'tools/proto/sketch.py', 'tools/build_all.sh', 'tools/hd2d/LICENSE', 'tools/hd2d/make_areas.py', 'tools/hd2d/test_pictures.py',
         'packaging/version.txt', 'runtime/runtime.h', 'runtime/dsmodule.h', 'runtime/module_fast.h', 'runtime/code_names.h', 'runtime/module_stubs.c',
         'third_party/pcrecomp/tools/disasm/decode16.py', 'third_party/pcrecomp/tools/disasm/test_decode16.py',
         'third_party/pcrecomp/tools/lift/lift16.py', 'third_party/pcrecomp/tools/lift/lift_selftest.py',
         'third_party/pcrecomp/runtime/recomp16/cpu.h', 'third_party/pcrecomp/LICENSE',
         'entries/ds1/misses.txt', 'entries/ds1o-0123abcd/misses.txt', 'entries/ds1o-0123abcd/inside.txt',
         'entries/ds1o-0123abcd/carry.txt')
UNTRACKED = ('tools/scratch.py', 'entries/mine/misses.txt')     # a developer's own: never in a release
REFUSING_GIT = """#!/bin/sh
echo "fatal: detected dubious ownership in repository at '$PWD'" >&2
exit 128
"""


def git(cwd, *args):
    subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t', *args], cwd=cwd, check=True, capture_output=True)


@unittest.skipUnless(shutil.which('git'), 'needs git')
class StageReleaseBuilder(unittest.TestCase):
    def setUp(self):
        self.top = Path(tempfile.mkdtemp(prefix='stage-'))
        self.addCleanup(shutil.rmtree, self.top, True)
        self.root = self.top / 'repo'
        for name in FILES + UNTRACKED:
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).write_text(f'{name}\n')
        self.out = self.top / 'release'
        self.out.mkdir()

    def track(self, *paths):
        git(self.root, 'init', '-q')
        git(self.root, 'add', '--', *paths)

    def run_script(self, **env):
        # (GIT_CEILING_DIRECTORIES: a stand-in with no .git is no part of a repository above the temporary folder)
        env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(self.top), **env)
        return subprocess.run(['sh', str(REPO / 'tools' / 'stage_release_builder.sh'), str(self.out)],
                              cwd=self.root, capture_output=True, text=True, env=env)

    def staged(self, folder):
        base = self.out / 'builder' / folder
        return sorted(str(p.relative_to(base)) for p in base.rglob('*') if p.is_file())

    def test_the_tracked_tools_and_lists_are_staged(self):
        self.track(*FILES)
        out = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual(self.staged('tools'), ['build_game.py', 'hd2d/LICENSE', 'hd2d/make_areas.py', 'lift.py'])    # (of the folders below tools/ only hd2d, without its tests; nothing untracked)
        self.assertEqual(self.staged('entries'), ['ds1/misses.txt', 'ds1o-0123abcd/carry.txt',
                                                  'ds1o-0123abcd/inside.txt', 'ds1o-0123abcd/misses.txt'])
        self.assertEqual(self.staged('third_party/pcrecomp/tools'), ['disasm/decode16.py', 'lift/lift16.py'])
        for name in ('README.md', 'PLAYING.md', 'START-HERE.txt', 'LICENSE.txt'):   # (the player's documents, at the top)
            self.assertTrue((self.out / name).is_file(), name)

    def test_a_git_that_refuses_the_checkout_fails(self):
        self.track(*FILES)
        (self.top / 'bin').mkdir()
        (self.top / 'bin' / 'git').write_text(REFUSING_GIT)
        (self.top / 'bin' / 'git').chmod(0o755)
        out = self.run_script(PATH=f"{self.top / 'bin'}{os.pathsep}{os.environ['PATH']}")
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('dubious ownership', out.stderr)
        self.assertIn('stage_release_builder.sh: git ls-files', out.stderr)

    def test_no_git_checkout_fails(self):
        out = self.run_script()
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('stage_release_builder.sh: git ls-files', out.stderr)

    def test_no_tracked_tool_fails(self):
        self.track('README.md', *(f for f in FILES if f.startswith('entries/')))
        out = self.run_script()
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('stage_release_builder.sh: git tracks no tools/*.py', out.stderr)

    def test_no_tracked_list_fails(self):
        self.track(*(f for f in FILES if not f.startswith('entries/')))
        out = self.run_script()
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('stage_release_builder.sh: git tracks no entries/', out.stderr)


if __name__ == '__main__':
    unittest.main()
