"""tools/start_mod.py and `dsun --obsidian`: the Obsidian Edition that came with the program, from
RecompLauncher's tile to the mod's Loader.

The start through the program itself needs the module-free executable in DS_METER_EXE (as
test_prepare.py does); a stand-in Loader says how it was started.
"""
import contextlib
import errno
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import unittest.mock

REPO = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(REPO / 'tools'), str(REPO / 'tests/unit')]
import new_file  # noqa: E402
import start_mod  # noqa: E402
import whole_copies  # noqa: E402

LOADER = r'''
import json, os, sys
json.dump({'args': sys.argv[1:], 'cwd': os.getcwd(), 'saves': os.environ.get('DS_LOADER_SAVES'),
           'data': os.environ.get('RECOMPLAUNCHER_DATA'), 'other': os.environ.get('DS_OTHER_GAME')}, open('started.json', 'w'))
print('the Loader speaks', flush=True)
sys.exit(int(open('exit').read()) if os.path.exists('exit') else 0)
'''

OBJECTS = {'ds1': 'SEGOBJEX.GFF', 'ds2': 'OBJEX.GFF'}            # (each game's objects: what tells its copy)
ARCHIVE = whole_copies.archive()
MOD_TESTS = Path(os.environ.get('DS_MOD') or REPO.parent / 'darksun-obsidian-edition/obsidian-edition') / 'tests'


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
            self.put(self.games[tag], {'DSUN.EXE': '\0' * size, OBJECTS[tag]: ARCHIVE, 'RESOURCE.GFF': ARCHIVE})

    def put(self, root, files):
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(text if isinstance(text, bytes) else text.encode())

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
        copy, start_mod.shutil.copyfileobj = shutil.copyfileobj, None
        try:
            with self.assertRaises(TypeError):
                start_mod.sync(str(self.mod), str(self.home))
        finally:
            start_mod.shutil.copyfileobj = copy
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertTrue((self.home / 'dsloader/new.py').exists())
        self.assertFalse((self.home / 'areas/old.json').exists())

    def test_a_file_gone_from_the_copy_comes_back(self):
        """#344: with the version the same nothing was copied, and the Loader stopped at every start."""
        self.put(self.mod, {'dsloader/data.json': '{}'})
        start_mod.sync(str(self.mod), str(self.home))
        main, data = self.home / 'dsloader/__main__.py', self.home / 'dsloader/data.json'
        main.unlink()
        self.put(self.home, {'settings.json': 'mine', 'dsloader/data.json': 'written by the Loader'})
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual(main.read_text(), LOADER)
        main.write_text('')                                             # (cut short)
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual(main.read_text(), LOADER)
        self.assertFalse(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual(data.read_text(), 'written by the Loader')
        self.assertEqual((self.home / 'settings.json').read_text(), 'mine')

    def test_what_a_loader_run_in_the_release_left_there_is_not_the_mods(self):
        """#345: settings made by the mod started without a data folder went over the player's, and an update
        without them then took the player's away. With the release's list of files, and without one."""
        left = {'settings.json': 'the release folder', 'Journal/one.json': 'j', 'dos/DSUNLOG.EXE': 'made'}
        mine = {name: 'mine' for name in left}
        for listed in (True, False):
            with self.subTest(listed=listed):
                shutil.rmtree(self.home, ignore_errors=True)
                self.put(self.mod, {'SOURCE.txt': 'one', **left, 'FILES.txt': 'SOURCE.txt\nareas/old.json\ndsloader/__main__.py\n'})
                if not listed:
                    (self.mod / 'FILES.txt').unlink()
                    (self.mod / 'dos/DSUNLOG.EXE').unlink()              # (made again at each start: no loss)
                self.put(self.home, mine)
                start_mod.sync(str(self.mod), str(self.home))
                for name in left:
                    self.assertEqual((self.home / name).read_text(), 'mine', name)
                    (self.mod / name).unlink(missing_ok=True)
                self.put(self.mod, {'SOURCE.txt': 'two'})
                start_mod.sync(str(self.mod), str(self.home))
                for name in left:
                    self.assertEqual((self.home / name).read_text(), 'mine', name)

    def test_saves_that_wait_to_be_put_back(self):
        """#422: what a map's test from the area editor put aside, the player's items and the note of a copy are the player's,
        whichever list names them: none, one that can't be read, or an older start's own."""
        left = {'area-test-saves/0.sav': 'the release folder', 'area-test-saves/saves.json': 'the release folder', 'dos/RAVITEMS.GFF': 'x',
                'dos/sl-area-items.json': 'x', 'dos/wotr-area-numbers.json': 'x',
                'carried-over.txt': 'x', 'Named saves (Wake of the Ravager)/a/one.sav': 'x'}
        mine = {name: 'mine' for name in left}
        for listed in (None, b'\xff\xfe\x00', '\n'.join(['SOURCE.txt', 'dsloader/__main__.py', *left]).encode()):
            with self.subTest(listed=listed):
                shutil.rmtree(self.home, ignore_errors=True)
                (self.mod / 'FILES.txt').unlink(missing_ok=True)
                self.put(self.mod, {'SOURCE.txt': 'one', **left, **({'FILES.txt': listed} if listed else {})})
                self.put(self.home, mine)
                start_mod.sync(str(self.mod), str(self.home))
                stamp = self.home / (start_mod.STAMP + '.files')
                self.assertEqual(set(json.loads(stamp.read_text())) & set(left), set())
                stamp.write_text(json.dumps(json.loads(stamp.read_text()) + list(left)))
                for name in left:
                    (self.mod / name).unlink()
                self.put(self.mod, {'SOURCE.txt': 'two'})
                start_mod.sync(str(self.mod), str(self.home))
                self.assertEqual({name: (self.home / name).read_text() for name in left}, mine)

    def test_a_map_of_the_player_s_is_not_the_mod_s(self):
        """One the mod brings later under the same name, one changed with the area editor, and one made where the mod is unpacked,
        which without its list looks like the mod's: each is kept, under a name the mod doesn't load."""
        def names(files):
            return {'FILES.txt': '\n'.join(['SOURCE.txt', 'dsloader/__main__.py', *files])}
        self.put(self.mod, {'areas/sl/pens.json': 'one', 'areas/sl/gone.json': 'one', 'areas/sl/well.json': 'one'})
        self.put(self.mod, names(['areas/sl/pens.json', 'areas/sl/gone.json', 'areas/sl/well.json']))
        start_mod.sync(str(self.mod), str(self.home))
        self.put(self.home, {'areas/sl/isle.json': 'mine', 'areas/sl/well.json': 'changed'})
        (self.mod / 'areas/sl/gone.json').unlink()
        self.put(self.mod, {'SOURCE.txt': 'two', 'areas/sl/pens.json': 'two', 'areas/sl/isle.json': 'two', 'areas/sl/well.json': 'two'})
        self.put(self.mod, names(['areas/sl/pens.json', 'areas/sl/isle.json', 'areas/sl/well.json']))
        def maps():
            return {at.name: at.read_text() for at in (self.home / 'areas/sl').iterdir()}
        want = {'pens.json': 'two', 'isle.json': 'two', 'well.json': 'two',
                'Older version - isle.json.kept': 'mine', 'Older version - well.json.kept': 'changed'}
        copy, start_mod.shutil.copyfileobj = shutil.copyfileobj, None              # (a copy that stops)
        try:
            with self.assertRaises(TypeError):
                start_mod.sync(str(self.mod), str(self.home))
        finally:
            start_mod.shutil.copyfileobj = copy
        self.assertEqual((maps()['isle.json'], [name for name in maps() if name.endswith('.kept')]), ('mine', []))
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual(maps(), want)
        (self.mod / 'FILES.txt').unlink()
        self.put(self.mod, {'SOURCE.txt': 'three', 'areas/sl/made.json': 'mine'})
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual(maps(), {**want, 'made.json': 'mine'})
        (self.mod / 'areas/sl/made.json').unlink()
        self.put(self.mod, {'SOURCE.txt': 'four', **names(['areas/sl/pens.json', 'areas/sl/isle.json', 'areas/sl/well.json'])})
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual(maps(), {**want, 'Older version - made.json.kept': 'mine'})

    def test_a_map_in_folders_of_another_case(self):
        """#437"""
        self.put(self.mod, {'Areas/SL/m.json': 'release'})
        self.put(self.home, {'Areas/SL/m.json': 'mine'})
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual({at.name: at.read_text() for at in (self.home / 'Areas/SL').iterdir()},
                         {'m.json': 'release', 'Older version - m.json.kept': 'mine'})

    def test_a_map_the_drive_fails_to_tell_of(self):
        """An error at any one look is no proof that the player's map is gone: at an update, and at a start like the last."""
        self.put(self.mod, {'areas/sl/isle.json': 'release', 'FILES.txt': 'areas/sl/isle.json\n'})
        real = os.stat, os.lstat
        for source in ('one', 'two'):
            for fails in range(1, 12):
                shutil.rmtree(self.home, ignore_errors=True)
                start_mod.sync(str(self.mod), str(self.home))
                self.put(self.home, {'areas/sl/isle.json': 'mine'})
                self.put(self.mod, {'SOURCE.txt': source})
                looks = []
                def failing(do):
                    def look(at, *a, **k):
                        if str(at).endswith('isle.json') and str(at).startswith(str(self.home)):
                            looks.append(at)
                            if len(looks) == fails:
                                raise OSError(errno.EIO, 'it failed', at)
                        return do(at, *a, **k)
                    return look
                os.stat, os.lstat = map(failing, real)
                try:
                    with contextlib.suppress(OSError):
                        start_mod.sync(str(self.mod), str(self.home))
                finally:
                    os.stat, os.lstat = real
                self.put(self.mod, {'SOURCE.txt': 'one'})
                self.assertIn('mine', [at.read_text() for at in (self.home / 'areas/sl').iterdir()], (source, fails))
                if source == 'one':
                    self.assertEqual((self.home / 'areas/sl/isle.json').read_text(), 'mine')

    def test_a_map_saved_as_it_is_updated(self):
        """At every line: the player's stays, the first and the second."""
        for gone in (False, True):
            for n in range(1, 10000, 1 if os.name != 'nt' else 5):
                shutil.rmtree(self.home, ignore_errors=True)
                self.put(self.mod, {'SOURCE.txt': 'one', 'areas/sl/isle.json': 'old', 'FILES.txt': 'areas/sl/isle.json\n'})
                start_mod.sync(str(self.mod), str(self.home))
                at, lines = self.home / 'areas/sl/isle.json', []
                at.write_text('first')
                self.put(self.mod, {'SOURCE.txt': 'two', 'areas/sl/isle.json': 'new'})
                if gone:
                    (self.mod / 'areas/sl/isle.json').unlink()
                def trace(frame, event, arg):
                    if frame.f_code.co_filename != start_mod.__file__:
                        return None
                    if event == 'line':
                        lines.append(frame.f_lineno)
                        if len(lines) == n:
                            (at.parent / 'x').write_text('second')
                            try:
                                os.replace(at.parent / 'x', at)
                            except PermissionError:       # (Windows keeps it out while the map is open here)
                                kept_out.append(n)
                                os.remove(at.parent / 'x')
                    return trace
                kept_out = []
                sys.settrace(trace)
                try:
                    start_mod.sync(str(self.mod), str(self.home))
                finally:
                    sys.settrace(None)
                if len(lines) < n:
                    break
                got = sorted(at.read_text() for at in at.parent.iterdir())
                self.assertTrue('second' in got or (kept_out and os.name == 'nt'), (n, got))
                self.assertLessEqual(len(got), 3, (n, got))
            self.assertGreater(n, 50)

    @unittest.skipIf(not hasattr(os, 'getuid') or os.getuid() == 0, 'not for an administrator')
    def test_a_folder_that_can_t_be_written(self):
        """With nothing to copy there the mod starts all the same."""
        start_mod.sync(str(self.mod), str(self.home))
        self.home.chmod(0o555)
        self.addCleanup(self.home.chmod, 0o755)
        with start_mod.only_one(str(self.home)):
            self.assertFalse(start_mod.sync(str(self.mod), str(self.home)))

    def test_a_file_that_a_power_cut_left_empty(self):
        self.put(self.mod, {'dos/table.bin': 'the mod\'s'})
        start_mod.sync(str(self.mod), str(self.home))
        (self.home / 'dos/table.bin').write_text('')
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual((self.home / 'dos/table.bin').read_text(), "the mod's")

    def test_a_map_that_a_power_cut_left_empty(self):
        self.put(self.mod, {'areas/sl/m.json': "the mod's"})
        start_mod.sync(str(self.mod), str(self.home))
        (self.home / 'areas/sl/m.json').write_text('')
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual((self.home / 'areas/sl/m.json').read_text(), "the mod's")
        self.assertEqual(os.listdir(self.home / 'areas/sl'), ['m.json'])

    def test_the_files_are_on_the_disk_before_the_stamp_says_so(self):
        seen, settle = [], start_mod.settle
        def settles(home, names):
            seen.append(((self.home / start_mod.STAMP).exists(), sorted(names)))
            settle(home, names)
        start_mod.settle = settles
        try:
            start_mod.sync(str(self.mod), str(self.home))
            (self.home / 'SOURCE.txt').unlink()
            start_mod.sync(str(self.mod), str(self.home))
            start_mod.sync(str(self.mod), str(self.home))
        finally:
            start_mod.settle = settle
        self.assertEqual(seen, [(False, sorted(start_mod.files_of(str(self.mod)))), (True, ['SOURCE.txt'])])

    def test_what_a_stop_left_is_cleared_away(self):
        start_mod.sync(str(self.mod), str(self.home))
        self.put(self.home, {'SOURCE.txt.0123456789ab.new': 'half', 'dsloader/x.py.0123456789ab.new': 'half', 'areas/mine.new': 'mine'})
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual([str(at.relative_to(self.home)) for at in self.home.rglob('*.new')], [os.path.join('areas', 'mine.new')])

    def test_a_list_that_is_none(self):
        start_mod.sync(str(self.mod), str(self.home))
        self.put(self.mod, {'SOURCE.txt': 'two'})
        for end in ('.files', '.maps'):
            self.put(self.home, {start_mod.STAMP + end: '5'})
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        self.assertEqual((self.home / 'SOURCE.txt').read_text(), 'two')

    def test_another_loader_changes_the_settings_meanwhile(self):
        """It holds settings.lock for that (the mod's launch.update_settings): neither change is lost."""
        self.put(self.home, {'settings.json': '{"mine": 1}'})
        with open(self.home / 'settings.lock', 'w+b') as f:
            self.assertTrue(new_file.lock(f.fileno(), 5))
            started = threading.Thread(target=start_mod.know_folders, args=(str(self.home), {'game_dir': str(self.games['ds1'])}))
            started.start()
            time.sleep(0.3)
            self.assertEqual((self.home / 'settings.json').read_text(), '{"mine": 1}')
            self.put(self.home, {'settings.json': '{"mine": 2}'})
        started.join()
        self.assertEqual(json.loads((self.home / 'settings.json').read_text()), {'mine': 2, 'game_dir': str(self.games['ds1'])})

    def test_a_folder_that_can_t_be_looked_at_stays_chosen(self):
        self.put(self.home, {'settings.json': json.dumps({'game_dir': 'far'})})
        def fails(at):
            raise OSError(errno.EIO, 'the drive fails', at)
        kind, start_mod.kind = start_mod.kind, fails
        try:
            start_mod.know_folders(str(self.home), {'game_dir': str(self.games['ds1'])})
        finally:
            start_mod.kind = kind
        self.assertEqual(json.loads((self.home / 'settings.json').read_text()), {'game_dir': 'far'})

    def test_two_starts_at_once(self):
        """One waits for the other: neither finds the mod half made."""
        self.put(self.mod, {f'dsloader/m{n}.py': 'x' * n for n in range(40)})
        code = ('import sys; sys.path.insert(0, sys.argv[1]); import start_mod\n'
                'with start_mod.only_one(sys.argv[3]): start_mod.sync(*sys.argv[2:])')
        for _ in range(4):
            shutil.rmtree(self.home, ignore_errors=True)
            both = [subprocess.Popen([sys.executable, '-c', code, str(REPO / 'tools'), str(self.mod), str(self.home)]) for _ in range(3)]
            self.assertEqual([p.wait() for p in both], [0, 0, 0])
            self.assertFalse(start_mod.sync(str(self.mod), str(self.home)))

    def test_a_file_that_only_changed_its_case(self):
        """The old name isn't removed where it is the new one's too (Windows, or here a second name of the same file)."""
        self.put(self.mod, {'areas/sl/m.json': 'release'})
        start_mod.sync(str(self.mod), str(self.home))
        shutil.move(self.mod / 'areas/sl', self.mod / 'areas/SL')
        self.put(self.mod, {'SOURCE.txt': 'two'})
        if not (self.home / 'areas/SL').exists():
            (self.home / 'areas/SL').symlink_to(self.home / 'areas/sl')
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual((self.home / 'areas/SL/m.json').read_text(), 'release')
        self.assertEqual(len(list((self.home / 'areas/sl').iterdir())), 1)

    @unittest.skipIf(os.name == 'nt', 'links are for administrators there')
    def test_a_link_where_a_new_file_is_written(self):
        """#436: neither the names the copy had for its own, nor the files it puts there, are written through a link."""
        for name in ('SOURCE.txt', start_mod.STAMP, start_mod.STAMP + '.files', start_mod.STAMP + '.maps', 'settings.json'):
            for end in ('.new', ''):
                shutil.rmtree(self.home, ignore_errors=True)
                self.put(self.home, {'Named saves/only.sav': '{}'})
                (self.home / (name + end)).symlink_to(self.home / 'Named saves/only.sav')
                start_mod.sync(str(self.mod), str(self.home))
                start_mod.know_folders(str(self.home), {'game_dir': str(self.games['ds1'])})
                self.assertEqual((self.home / 'Named saves/only.sav').read_text(), '{}', name + end)
                self.assertFalse(start_mod.sync(str(self.mod), str(self.home)))

    def test_a_list_that_names_files_outside_the_mods_folder(self):
        """A FILES.txt, or the copy's own list, with ../ in it copied and deleted files beside the data folder."""
        mine = {'data/dsun.ini': 'mine', 'outside.txt': 'mine'}
        self.put(self.root, mine)
        bad = ['../dsun.ini', '../../outside.txt', 'areas/../../dsun.ini', '..\\dsun.ini', 'areas\\..\\..\\dsun.ini', str(self.root / 'outside.txt'),
               'C:\\outside.txt', 'C:outside.txt', 'areas//old.json', './areas/old.json', '.. /dsun.ini', '', '.']
        self.put(self.mod.parent, {'dsun.ini': 'theirs'})
        self.put(self.mod, {'FILES.txt': '\n'.join(['SOURCE.txt', 'areas/old.json', 'dsloader/__main__.py', *bad]) + '\n'})
        self.assertEqual(start_mod.files_of(str(self.mod)), ['SOURCE.txt', 'areas/old.json', 'dsloader/__main__.py'])
        start_mod.sync(str(self.mod), str(self.home))
        stamp = self.home / (start_mod.STAMP + '.files')
        stamp.write_text(json.dumps(json.loads(stamp.read_text()) + bad + [7, None]))
        self.put(self.mod, {'SOURCE.txt': 'two'})
        self.assertTrue(start_mod.sync(str(self.mod), str(self.home)))
        for name, text in mine.items():
            self.assertEqual((self.root / name).read_text(), text, name)
        self.assertEqual((self.home / 'areas/old.json').read_text(), '{}')

    def test_settings_an_older_start_took_for_the_mods_are_kept(self):
        start_mod.sync(str(self.mod), str(self.home))
        stamp = self.home / (start_mod.STAMP + '.files')
        stamp.write_text(json.dumps(json.loads(stamp.read_text()) + ['settings.json']))
        self.put(self.home, {'settings.json': 'mine'})
        self.put(self.mod, {'SOURCE.txt': 'two'})
        start_mod.sync(str(self.mod), str(self.home))
        self.assertEqual((self.home / 'settings.json').read_text(), 'mine')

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
        with unittest.mock.patch('builtins.open', side_effect=FileNotFoundError):    # (a drive's slip: it is there a moment later)
            start_mod.know_folders(str(self.home), folders)
        self.assertEqual(settings.read_text(), '{held')
        settings.unlink()
        if os.name != 'nt':                                              # (and on a drive that is off: a file here would hide it)
            settings.symlink_to(self.root / 'drive/settings.json')
            start_mod.know_folders(str(self.home), folders)
            self.assertTrue(settings.is_symlink())


@unittest.skipUnless(os.environ.get('DS_METER_EXE') and os.name == 'posix', 'needs module-free dsun')
class Start(Case):
    def setUp(self):
        super().setUp()
        self.exe = self.root / 'dsun'
        shutil.copy(os.environ['DS_METER_EXE'], self.exe)
        (self.root / 'builder/tools').mkdir(parents=True)
        for name in ('start_mod.py', 'new_file.py', 'find_other_game.py'):
            shutil.copy(REPO / 'tools' / name, self.root / 'builder/tools')
        (self.root / 'builder/tools/build_game.py').write_text('')

    def run_it(self, *args, data=True, **more):
        env = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY', 'RECOMPLAUNCHER_DATA', 'DS_LOADER_SAVES', 'DS_OTHER_GAME')}
        env.update(PYTHON=sys.executable, HOME=str(self.root), **({'RECOMPLAUNCHER_DATA': 'data'} if data else {}), **more)
        return subprocess.run([str(self.exe), *args], cwd=self.root, env=env, capture_output=True, text=True, timeout=60)

    def test_each_tile_starts_the_loader_on_its_game(self):
        self.data.mkdir()
        (self.data / 'dsun.ini').write_text(f"ds1={self.games['ds1']}\nds2={self.games['ds2']}\n")
        for tag, flag in (('ds1', '--game-dir'), ('ds2', '--ravager')):
            r = self.run_it('--obsidian', f'--game={self.games[tag]}')
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(self.started(), {'args': ['launch', flag, str(self.games[tag]), '--recompiled', str(self.exe)],
                                              'cwd': str(self.home), 'saves': str(self.data / 'saves'), 'data': str(self.data) + '/',
                                              'other': str(self.games['ds2' if tag == 'ds1' else 'ds1'])})
        self.assertEqual(json.loads((self.home / 'settings.json').read_text()),
                         {'game_dir': str(self.games['ds1']), 'wotr_dir': str(self.games['ds2'])})
        self.assertIn('the Loader speaks', (self.data / 'loader.log').read_text())
        self.assertFalse((self.mod / 'started.json').exists())          # (the release's own folder is left alone)

    def test_the_loader_is_told_of_a_copy_this_program_cannot_play(self):
        """An original disc's Wake of the Ravager is enough for the mod's Shattered Lands, which needs its files."""
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertIsNone(self.started()['other'])                      # (none known: the Loader looks, and asks)
        disc = self.disc()
        self.put(self.data, {'dsun.ini': f'ds2files={disc}\n'})
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(self.started()['other'], str(disc))
        (disc / 'OBJEX.GFF').unlink()                                   # (it is gone since)
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertIsNone(self.started()['other'])

    def disc(self):
        disc = self.root / 'disc'
        self.put(disc, {'DSUN.EXE': 'another version', 'OBJEX.GFF': ARCHIVE, 'RESOURCE.GFF': ARCHIVE})
        return disc

    def without_the_loader(self, *picked, played='ds1'):
        """--mod with a screen but no window to be had, a folder chooser that answers PICKED in turn: what the log says."""
        self.put(self.mod, {'dos/DSUNLOG.EXE': 'x', 'dos/DSUNLOG2.EXE': 'x'})
        self.put(self.root, {'answers': ''.join(f'{p}\n' for p in picked),
                             'bin/zenity': f'#!/bin/sh\nhead -n 1 "{self.root}/answers"\nsed -i 1d "{self.root}/answers"\n'})
        (self.root / 'bin/zenity').chmod(0o755)
        self.run_it('--mod', str(self.mod), f"--game={self.games[played]}", '--build-only', DISPLAY=':0',
                    SDL_VIDEODRIVER='missing-test-driver', PATH=f"{self.root}/bin:{os.environ['PATH']}")
        return (self.data / 'dsun.log').read_text()

    def test_a_start_without_the_loader_asks_for_the_other_game(self):
        log = self.without_the_loader()
        self.assertIn("Obsidian Edition needs both games: Wake of the Ravager isn't found", log)
        self.assertIn("the Obsidian Edition not started: Wake of the Ravager isn't found", log)
        self.assertNotIn("the mod's files from", log)
        disc = self.disc()
        log = self.without_the_loader(self.games['ds1'], disc)           # (the wrong game's folder first)
        self.assertIn("doesn't hold Wake of the Ravager", log)
        self.assertIn("the mod's files from", log)
        self.assertIn(f'ds2files={disc}', (self.data / 'dsun.ini').read_text())
        self.assertNotIn('needs both games', self.without_the_loader())  # (remembered)

    def picked(self, *folders, loader_has=None):
        """The picker with no window to be had, which takes its first button, Shattered Lands with the mod: what the log
        says. FOLDERS: what the folder chooser answers in turn; LOADER_HAS: where the mod's Loader finds Wake of the Ravager."""
        self.put(self.mod, {'dsloader/bothgames.py': f"SL, WOTR = 'sl', 'wotr'\ndef find(game, beside): return {loader_has!r} if game == WOTR else None\n",
                            'dsloader/ravager.py': 'def is_wotr_dir(folder): return False\n'})
        self.put(self.root, {'dsun.ini': f"ds1={self.games['ds1']}\n", 'answers': ''.join(f'{f}\n' for f in folders),
                             'bin/zenity': f'#!/bin/sh\nhead -n 1 "{self.root}/answers"\nsed -i 1d "{self.root}/answers"\n'})
        (self.root / 'bin/zenity').chmod(0o755)
        (self.mod / 'started.json').unlink(missing_ok=True)
        r = self.run_it(data=False, DISPLAY=':0', SDL_VIDEODRIVER='missing-test-driver', PATH=f"{self.root}/bin:{os.environ['PATH']}")
        for _ in range(50):                                             # (the Loader is a program of its own)
            if (self.mod / 'started.json').exists() or "not started" in r.stderr:
                break
            time.sleep(0.1)
        return r.stderr

    def test_the_picker_asks_for_the_other_game_before_the_loader(self):
        said = "Obsidian Edition needs both games: Wake of the Ravager isn't found"
        disc = self.disc()
        log = self.picked(disc)
        self.assertIn("the Loader doesn't find it either", log)
        self.assertIn(said, log)
        self.assertEqual(json.loads((self.mod / 'started.json').read_text())['other'], str(disc))
        log = self.picked(loader_has='/its/own')                        # (the Loader has it in its settings: nothing is asked)
        self.assertIn('the Loader finds it', log)
        self.assertNotIn(said, log)
        self.assertIsNone(json.loads((self.mod / 'started.json').read_text())['other'])
        log = self.picked()                                             # (none shown: nothing starts)
        self.assertIn(said, log)
        self.assertFalse((self.mod / 'started.json').exists())

    def test_the_log_starts_with_the_programs_version(self):
        self.assertEqual(self.picked('').splitlines()[0], '[main] Dark Sun Recompiled (not a release)')
        (self.root / 'builder/version.txt').write_text('0.3.8\n')
        self.assertEqual(self.picked('').splitlines()[0], '[main] Dark Sun Recompiled 0.3.8')

    def test_a_program_left_behind_is_not_the_other_game(self):
        """#387: the rest of the game moved away, its DSUN.EXE left in the folder remembered: both ways round."""
        for played, other, name in (('ds1', 'ds2', 'Wake of the Ravager'), ('ds2', 'ds1', 'Shattered Lands')):
            with self.subTest(played=played):
                moved = self.root / 'moved' / other
                for gone in (OBJECTS[other], 'RESOURCE.GFF'):            # (either file missing is enough)
                    self.put(self.data, {'dsun.ini': f'{other}={self.games[other]}\n'})
                    whole = self.games[other] / gone
                    whole.rename(self.root / 'aside')
                    self.run_it('--obsidian', f'--game={self.games[played]}')
                    self.assertIsNone(self.started()['other'])
                    log = self.without_the_loader(played=played)
                    self.assertIn(f"Obsidian Edition needs both games: {name} isn't found", log)
                    self.assertNotIn("the mod's files from", log)
                    (self.root / 'aside').rename(whole)
                (self.games[other] / OBJECTS[other]).unlink()
                self.put(moved, {'DSUN.EXE': (self.games[other] / 'DSUN.EXE').read_text(), OBJECTS[other]: ARCHIVE, 'RESOURCE.GFF': ARCHIVE})
                self.assertIn("the mod's files from", self.without_the_loader(moved, played=played))
                self.assertIn(f'{other}={moved}\n', (self.data / 'dsun.ini').read_text())
                self.run_it('--obsidian', f'--game={self.games[played]}')
                self.assertEqual(self.started()['other'], str(moved))
                self.put(self.games[other], {OBJECTS[other]: ARCHIVE})

    def test_what_counts_as_a_whole_copy(self):
        """The cases the mod's Loader is tested on too, where the same answers are needed (whole_copies.py; #397, #398)."""
        for played, other in (('ds1', 'ds2'), ('ds2', 'ds1')):
            for number, (what, change, counts) in enumerate(whole_copies.CASES):
                with self.subTest(other=other, folder=what):
                    folder = whole_copies.lay(self.root / f'{other}-{number}', other == 'ds2', change)
                    for line in (other, f'{other}files'):                 # (each line alone: one hid the other's fault, #419)
                        self.put(self.data, {'dsun.ini': f'{line}={folder}\n'})
                        self.run_it('--obsidian', f'--game={self.games[played]}')
                        self.assertEqual(self.started()['other'], folder if counts else None, line)

    def test_a_folder_named_in_mixed_case_is_taken_without_the_loader(self):
        """#397: a player with both games was asked for one of them."""
        change = next(change for what, change, counts in whole_copies.CASES if 'Objex.GFF' in what)
        folder = whole_copies.lay(self.root / 'mixed', True, change)
        self.put(self.data, {'dsun.ini': f'ds2={folder}\n'})
        log = self.without_the_loader()
        self.assertNotIn('needs both games', log)
        self.assertIn("the mod's files from", log)

    def test_a_copy_deep_down(self):
        """#420: a folder's name longer than the room it was read into was cut off, and the game asked for again."""
        for played, other in (('ds1', 'ds2'), ('ds2', 'ds1')):
            folder = whole_copies.lay(self.root / other / whole_copies.DEEP, other == 'ds2', dict)
            for line in (other, f'{other}files'):
                with self.subTest(line=line):
                    self.put(self.data, {'dsun.ini': f'{line}={folder}\n'})
                    self.run_it('--obsidian', f'--game={self.games[played]}')
                    self.assertEqual(self.started()['other'], folder)
                    self.assertNotIn('needs both games', self.without_the_loader(played=played))
            (self.data / 'dsun.ini').unlink()
            self.assertIn("the mod's files from", self.without_the_loader(folder, played=played))
            self.assertIn(f'{other}={folder}\n', (self.data / 'dsun.ini').read_text())

    def test_steams_folders(self):
        """Found by itself in Steam's library, and wherever the player points in it ("Browse local files" opens the
        product's folder, four above the game's files), as in the mod's Loader."""
        steam = self.root / '.local/share/Steam'
        places = {tag: whole_copies.lay(steam / whole_copies.STEAM[tag == 'ds2'], tag == 'ds2', dict) for tag in ('ds1', 'ds2')}
        for played, other in (('ds1', 'ds2'), ('ds2', 'ds1')):
            (self.data / 'dsun.ini').unlink(missing_ok=True)
            self.run_it('--obsidian', f'--game={self.games[played]}')
            self.assertEqual(self.started()['other'], places[other])
        steam.rename(self.root / 'elsewhere')
        for played, other in (('ds1', 'ds2'), ('ds2', 'ds1')):
            place = chosen = self.root / 'elsewhere' / whole_copies.STEAM[other == 'ds2']
            while chosen != self.root:
                with self.subTest(other=other, chosen=chosen):
                    self.put(self.data, {'dsun.ini': f'{other}files={chosen}\n'})
                    self.run_it('--obsidian', f'--game={self.games[played]}')
                    self.assertEqual(self.started()['other'], str(place))
                chosen = chosen.parent

    def test_a_folder_on_a_drive_that_is_out_stays_remembered(self):
        self.put(self.data, {'dsun.ini': 'ds2=/no/such/drive/Dark Sun 2\n'})
        gog = self.root / 'GOG Games/Dark Sun Wake of the Ravager'
        whole_copies.lay(gog, True, dict)
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(self.started()['other'], str(gog))
        lines = (self.data / 'dsun.ini').read_text().splitlines()
        self.assertIn('ds2=/no/such/drive/Dark Sun 2', lines)
        self.assertIn(f'ds2files={gog}', lines)

    def test_the_folder_above_the_other_game_will_do(self):
        """As in the mod's Loader (bothgames.folder_in): chosen, or in the settings."""
        folder = whole_copies.lay(self.root / 'Dark Sun 2/RAVAGER', True, dict)
        self.put(self.root, {'Dark Sun 2/another folder/read.me': 'x'})
        self.assertIn("the mod's files from", self.without_the_loader(self.root / 'Dark Sun 2'))
        self.assertIn(f'ds2={folder}\n', (self.data / 'dsun.ini').read_text())
        self.put(self.data, {'dsun.ini': f"ds2files={self.root / 'Dark Sun 2'}\n"})
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(self.started()['other'], folder)

    @unittest.skipUnless((MOD_TESTS / 'whole_copies.py').is_file(), "needs the mod's tests beside this repository")
    def test_the_cases_are_the_mods(self):
        self.assertEqual((MOD_TESTS / 'whole_copies.py').read_text(), Path(whole_copies.__file__).read_text(),
                         "whole_copies.py is one list for both repositories: change both")

    def test_a_whole_copy_in_the_usual_place_beats_a_program_left_behind(self):
        (self.games['ds2'] / 'OBJEX.GFF').unlink()
        self.put(self.data, {'dsun.ini': f"ds2={self.games['ds2']}\n"})
        gog = self.root / 'GOG Games/Dark Sun Wake of the Ravager'
        self.put(gog, {'DSUN.EXE': '\0' * 634416, 'OBJEX.GFF': ARCHIVE, 'RESOURCE.GFF': ARCHIVE})
        self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(self.started()['other'], str(gog))

    def test_the_folder_the_loader_has_is_kept(self):
        self.put(self.mod, {'dos/DSUNLOG.EXE': 'x'})
        self.run_it(f"--game={self.games['ds1']}", '--cd', str(self.mod / 'dos'), '--build-only', DISPLAY=':0',
                    SDL_VIDEODRIVER='missing-test-driver', DS_OTHER_GAME=str(self.games['ds2']))
        self.assertIn(f"ds2={self.games['ds2']}", (self.data / 'dsun.ini').read_text())

    def test_the_loaders_failure_is_the_programs(self):
        self.put(self.home, {'exit': '3'})
        r = self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(r.returncode, 1)
        self.assertIn("Loader stopped (code 3)", (self.data / 'dsun.log').read_text())

    def test_a_saves_folder_that_cannot_be_made_is_said_before_the_loader_starts(self):
        self.put(self.data, {'saves': 'in the way'})
        r = self.run_it('--obsidian', f"--game-ds2={self.games['ds2']}")
        self.assertEqual(r.returncode, 1)
        self.assertIn("[say] The game can't be saved", (self.data / 'dsun.log').read_text())
        self.assertFalse((self.home / 'started.json').exists())

    def test_no_game_or_no_mod_is_said(self):
        r = self.run_it('--obsidian', f'--game={self.root}')
        self.assertEqual(r.returncode, 1)
        self.assertIn('no game to start', (self.data / 'dsun.log').read_text())
        self.assertIn("[say] That isn't the game's folder", (self.data / 'dsun.log').read_text())    # (a box: #348)
        shutil.rmtree(self.mod)
        r = self.run_it('--obsidian', f"--game={self.games['ds1']}")
        self.assertEqual(r.returncode, 1)
        self.assertIn('no Obsidian Edition came with this program', (self.data / 'dsun.log').read_text())
        self.assertIn('[say] The Obsidian Edition is missing', (self.data / 'dsun.log').read_text())

    def test_without_its_marker_the_mod_still_runs_from_the_data_folder(self):
        """#351: the tile refused it, and the picker ran it in the program's own folder and remembered that."""
        (self.mod / 'SOURCE.txt').unlink()
        r = self.run_it('--obsidian', f"--game-ds1={self.games['ds1']}")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.started()['cwd'], str(self.home))
        (self.home / 'started.json').unlink()
        (self.data / 'dsun.ini').write_text(f"ds1={self.games['ds1']}\n")
        # (the picker, with no window to be had, takes its first button: the mod's Shattered Lands)
        env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'DS_LOADER_SAVES')}
        env.update(PYTHON=sys.executable, HOME=str(self.root), RECOMPLAUNCHER_DATA=str(self.data), DISPLAY=':0', SDL_VIDEODRIVER='missing-test-driver')
        subprocess.run([str(self.exe)], cwd=self.root, env=env, capture_output=True, timeout=60)
        self.assertEqual(self.started()['cwd'], str(self.home))
        self.assertFalse((self.mod / 'started.json').exists())
        self.assertEqual([line for line in (self.data / 'dsun.ini').read_text().splitlines() if line.startswith('mod')], ['mod=own'])
        r = self.run_it('--obsidian', f"--game-ds1={self.games['ds1']}")
        self.assertFalse('copied' in (self.data / 'loader.log').read_text().split('Starting:')[-1])


if __name__ == '__main__':
    unittest.main()
