"""The Obsidian Edition found beside the program under its release zip's own name, as unzipping it makes it
(Windows' Extract All puts the zip's folder in another of the same name).

Needs the module-free executable in DS_METER_EXE (as test_prepare.py does).
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

EXE = os.environ.get('DS_METER_EXE')
ZIP = 'Dark-Sun-Shattered-Lands-Obsidian-Edition-'


@unittest.skipUnless(EXE, 'needs module-free dsun')
class ModBeside(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.program = self.root / 'darksun-recompiled'
        for tag, size in (('ds1', 611408), ('ds2', 634416)):
            game = self.program / 'game' / tag
            game.mkdir(parents=True)
            (game / 'DSUN.EXE').write_bytes(b'\0' * size)
        self.exe = self.program / Path(EXE).name
        shutil.copy2(EXE, self.exe)
        for lib in Path(EXE).parent.glob('*.dll'):
            shutil.copy2(lib, self.program)

    def mod(self, *at):
        root = self.root.joinpath(*at)
        for name in ('dsloader/__main__.py', 'dos/DSUNLOG.EXE', 'dos/DSUNLOG2.EXE'):
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text('x')
        return root

    def found(self, tag, again=False, cwd=None):
        """The mod's folder the program takes for TAG's game, or None. AGAIN: what the last start remembered is kept.
        CWD: the folder it is started from."""
        if not again:
            (self.program / 'dsun.ini').unlink(missing_ok=True)
        run = subprocess.run([str(self.exe), '--headless', '--build-only'], cwd=cwd or self.root, env={**os.environ, 'DS_GAME': tag},
                             capture_output=True, text=True, timeout=60)
        for line in (run.stdout + run.stderr).splitlines():
            if "the mod's files from " in line:
                return Path(line.split("the mod's files from ")[1]).resolve().parent
        return None

    def test_the_zips_folder_beside_or_in_the_programs_folder(self):
        for at in ((ZIP + '2.21.8',), (ZIP + '2.21.8', ZIP + '2.21.8'), ('darksun-recompiled', ZIP + '2.21.8')):
            root = self.mod(*at)
            for tag in ('ds1o', 'ds2o'):
                self.assertEqual(self.found(tag), root, (at, tag))
            shutil.rmtree(self.root.joinpath(*at))
            self.assertIsNone(self.found('ds1o'))

    def test_a_mod_in_the_folder_it_is_started_from_is_not_taken(self):
        """Its Loader is a program: one in the current folder, a folder of another's making, was run (and remembered
        in dsun.ini) before the mod beside the program."""
        for at in ('mod', 'obsidian-edition', 'darksun-obsidian-edition/obsidian-edition'):
            self.mod('a download', at)
        self.assertIsNone(self.found('ds1o', cwd=self.root / 'a download'))
        mine = self.mod(ZIP + '2.22.0')
        for tag in ('ds1o', 'ds2o'):
            self.assertEqual(self.found(tag, cwd=self.root / 'a download'), mine)

    def test_the_newest_version_is_taken(self):
        for version in ('2.21.10', '2.21.9', '2.9.12'):
            self.mod(ZIP + version)
        self.assertEqual(self.found('ds1o'), self.root / (ZIP + '2.21.10'))

    def test_a_newer_version_unzipped_later_is_taken(self):
        self.mod(ZIP + '2.21.10')
        self.assertEqual(self.found('ds1o'), self.root / (ZIP + '2.21.10'))
        self.mod(ZIP + '2.22.0')
        for tag in ('ds1o', 'ds2o'):
            self.assertEqual(self.found(tag, again=True), self.root / (ZIP + '2.22.0'), tag)

    def test_a_folder_named_in_dsun_ini_is_kept(self):
        self.mod(ZIP + '2.22.0')
        mine = self.mod('elsewhere', ZIP + '2.21.10')
        (self.program / 'dsun.ini').write_text(f'mod={mine}\n')
        self.assertEqual(self.found('ds1o', again=True), mine)

    def test_a_second_download_s_folder(self):
        """The browser names a zip it has already "... (1).zip", and Extract All its folder so; the one in it has the plain name."""
        for copy in (' (1)', ' - Copy', '(1)'):
            root = self.mod(ZIP + '2.21.8' + copy, ZIP + '2.21.8')
            self.assertEqual(self.found('ds1o'), root, copy)
            shutil.rmtree(root.parent)

    def test_the_mod_that_came_with_the_program_is_last(self):
        self.mod('darksun-recompiled', 'obsidian-edition')
        own = self.mod(ZIP + '2.21.8')
        self.assertEqual(self.found('ds1o'), own)


if __name__ == '__main__':
    unittest.main()
