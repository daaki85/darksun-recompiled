"""tools/start_mod.py and `dsun --obsidian`: the Obsidian Edition that came with the program, from
RecompLauncher's tile to the mod's Loader.

The start through the program itself needs the module-free executable in DS_METER_EXE (as
test_prepare.py does); a stand-in Loader says how it was started.
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import start_mod  # noqa: E402

LOADER = r'''
import json, os, sys
json.dump({'args': sys.argv[1:], 'cwd': os.getcwd(), 'saves': os.environ.get('DS_LOADER_SAVES'),
           'data': os.environ.get('RECOMPLAUNCHER_DATA')}, open('started.json', 'w'))
print('the Loader speaks', flush=True)
sys.exit(int(open('exit').read()) if os.path.exists('exit') else 0)
'''


class Case(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.mod = self.root / 'obsidian-edition'
        self.data = self.root / 'data'
        self.home = self.data / 'obsidian-edition'
        self.put(self.mod, {'SOURCE.txt': 'one', 'dsloader/__main__.py': LOADER, 'dsloader/__init__.py': '', 'areas/old.json': '{}'})
        self.games = {tag: self.root / tag for tag in ('ds1', 'ds2')}
        for tag, size in (('ds1', 611408), ('ds2', 634416)):
            self.games[tag].mkdir()
            (self.games[tag] / 'DSUN.EXE').write_bytes(b'\0' * size)

    def put(self, root, files):
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)

    def started(self):
        return json.loads((self.home / 'started.json').read_text())


class Sync(Case):
    def test_an_update_replaces_the_mods_files_and_keeps_the_players(self):
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertFalse(start_mod.sync(str(self.mod), str(self.home)))
        self.put(self.home, {'settings.json': '{"mine": 1}', 'areas/mine.json': 'mine', 'dos/DSUNLOG.EXE': 'made'})
        (self.mod / 'areas/old.json').unlink()
        self.put(self.mod, {'SOURCE.txt': 'two', 'dsloader/new.py': 'new'})
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertFalse((self.home / 'areas/old.json').exists())
        self.assertEqual((self.home / 'dsloader/new.py').read_text(), 'new')
        for name, text in (('settings.json', '{"mine": 1}'), ('areas/mine.json', 'mine'), ('dos/DSUNLOG.EXE', 'made')):
            self.assertEqual((self.home / name).read_text(), text)

    def test_a_copy_that_stopped_is_finished_at_the_next_start(self):
        start_mod.sync(str(self.mod), str(self.home))
        (self.mod / 'areas/old.json').unlink()
        self.put(self.mod, {'SOURCE.txt': 'two', 'dsloader/new.py': 'new'})
        copy, start_mod.shutil.copyfile = shutil.copyfile, None
        try:
            with self.assertRaises(TypeError):
                start_mod.sync(str(self.mod), str(self.home))
        finally:
            start_mod.shutil.copyfile = copy
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertTrue((self.home / 'dsloader/new.py').exists())
        self.assertFalse((self.home / 'areas/old.json').exists())

    def test_the_loader_is_told_where_the_games_are_unless_it_knows(self):
        self.home.mkdir(parents=True)
        folders = {'game_dir': str(self.games['ds1']), 'wotr_dir': str(self.games['ds2'])}
        start_mod.know_folders(str(self.home), folders)
        settings = self.home / 'settings.json'
        self.assertEqual(json.loads(settings.read_text()), folders)
        settings.write_text(json.dumps({'game_dir': str(self.root), 'wotr_dir': 'gone', 'mine': 1}))
        start_mod.know_folders(str(self.home), folders)
        self.assertEqual(json.loads(settings.read_text()), {'game_dir': str(self.root), 'wotr_dir': folders['wotr_dir'], 'mine': 1})
        settings.write_text('{held')
        start_mod.know_folders(str(self.home), folders)
        self.assertEqual(settings.read_text(), '{held')


@unittest.skipUnless(os.environ.get('DS_METER_EXE') and os.name == 'posix', 'needs module-free dsun')
class Start(Case):
    def setUp(self):
        super().setUp()
        self.exe = self.root / 'dsun'
        shutil.copy(os.environ['DS_METER_EXE'], self.exe)
        (self.root / 'builder/tools').mkdir(parents=True)
        shutil.copy(REPO / 'tools/start_mod.py', self.root / 'builder/tools')
        (self.root / 'builder/tools/build_game.py').write_text('')

    def run_it(self, *args, data=True):
        env = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY', 'RECOMPLAUNCHER_DATA', 'DS_LOADER_SAVES')}
        env.update(PYTHON=sys.executable, HOME=str(self.root), **({'RECOMPLAUNCHER_DATA': 'data'} if data else {}))
        return subprocess.run([str(self.exe), *args], cwd=self.root, env=env, capture_output=True, text=True, timeout=60)

    def test_each_tile_starts_the_loader_on_its_game(self):
        self.data.mkdir()
        (self.data / 'dsun.ini').write_text(f"ds1={self.games['ds1']}\nds2={self.games['ds2']}\n")
        for tag, flag in (('ds1', '--game-dir'), ('ds2', '--ravager')):
            r = self.run_it('--obsidian', f'--game={self.games[tag]}')
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(self.started(), {'args': ['launch', flag, str(self.games[tag]), '--recompiled', str(self.exe)],
                                              'cwd': str(self.home), 'saves': str(self.data / 'saves'), 'data': str(self.data) + '/'})
        self.assertEqual(json.loads((self.home / 'settings.json').read_text()),
                         {'game_dir': str(self.games['ds1']), 'wotr_dir': str(self.games['ds2'])})
        self.assertIn('the Loader speaks', (self.data / 'loader.log').read_text())
        self.assertFalse((self.mod / 'started.json').exists())          # (the release's own folder is left alone)

    def test_the_loaders_failure_is_the_programs(self):
        self.put(self.home, {'exit': '3'})
        r = self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(r.returncode, 1)
        self.assertIn("Loader stopped (code 3)", (self.data / 'dsun.log').read_text())

    def test_no_game_or_no_mod_is_said(self):
        r = self.run_it('--obsidian', f'--game={self.root}')
        self.assertEqual(r.returncode, 1)
        self.assertIn('no game to start', (self.data / 'dsun.log').read_text())
        shutil.rmtree(self.mod)
        r = self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(r.returncode, 1)
        self.assertIn('no Obsidian Edition came with this program', (self.data / 'dsun.log').read_text())


if __name__ == '__main__':
    unittest.main()
