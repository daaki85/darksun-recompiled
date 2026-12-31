"""tools/build_game.py finds the game's files by name in any case (no game files: dummy files in
temporary folders). On a case-sensitive file system a folder can hold a name twice (DSUN.EXE and
dsun.exe), and the one the folder happened to list first was taken: another one on another machine,
or after the folder was copied. The name as the game ships it now wins for the programs, which is how
the program itself looks for them; two files of a name that leave no such choice stop the build."""
import json
import os
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import build_game  # noqa: E402


class Stop(Exception):
    """The first tool the builder runs: as far as a test lets a build go."""


class Numbers(unittest.TestCase):
    def test_the_program_and_the_builder_agree(self):
        # (a build stamped with a number the program does not take would be made again at every start)
        c = (REPO / 'runtime' / 'build.c').read_text()
        for name, value in (('DS_BUILD_FORMAT', build_game.FORMAT), ('DS_BUILD_CODE', build_game.CODE)):
            self.assertEqual(re.findall(rf'^#define {name} (\d+)$', c, re.M), [str(value)])


class Find(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildgame-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.game = self.root / 'game'
        self.game.mkdir()

    def files(self, sizes):
        """Dummy files in the game folder, {name: size}; the test is skipped where the file system folds case."""
        for name, size in sizes.items():
            (self.game / name).write_bytes(b'\0' * size)
        if len(os.listdir(self.game)) != len(sizes):
            self.skipTest('this file system holds a name in one case only')

    def in_each_listing(self, check):
        """CHECK with the folder listed in each order: what is found must not depend on it."""
        real = os.listdir
        for backwards in (False, True):
            with self.subTest(backwards=backwards), \
                    mock.patch.object(build_game.os, 'listdir', lambda p='.': sorted(real(p), reverse=backwards)):
                check()

    def test_the_one_file_in_any_case(self):
        self.files({'dsun.exe': 1, 'Resource.Gff': 1})
        self.assertEqual(build_game.find(str(self.game), 'DSUN.EXE'), str(self.game / 'dsun.exe'))
        self.assertEqual(build_game.find(str(self.game), 'RESOURCE.GFF', exact_wins=False), str(self.game / 'Resource.Gff'))
        self.assertIsNone(build_game.find(str(self.game), 'CHARTRAN.EXE'))
        self.assertIsNone(build_game.find(str(self.game / 'nowhere'), 'DSUN.EXE'))
        self.assertIsNone(build_game.find(None, 'DSCLOG.EXE'))

    def test_the_name_the_game_ships_with_wins(self):
        self.files({'DSUN.EXE': 1, 'dsun.exe': 2, 'DSCLOG.EXE': 1, 'Dsclog.exe': 2, 'dsclog.exe': 3})

        def check():
            self.assertEqual(build_game.find(str(self.game), 'DSUN.EXE'), str(self.game / 'DSUN.EXE'))
            self.assertEqual(build_game.find(str(self.game), 'DSCLOG.EXE'), str(self.game / 'DSCLOG.EXE'))
        self.in_each_listing(check)

    def test_two_other_spellings_stop_the_build(self):
        self.files({'dsun.exe': 1, 'Dsun.exe': 2})

        def check():
            with self.assertRaises(build_game.BuildError) as stopped:
                build_game.find(str(self.game), 'DSUN.EXE')
            self.assertIn('Dsun.exe and dsun.exe', str(stopped.exception))
        self.in_each_listing(check)

    def test_a_file_the_game_opens_by_any_name_must_be_the_only_one(self):
        """DSUN_STRINGS.TXT and RESOURCE.GFF: the running program opens whichever its folder lists first
        (runtime/build.c's strings_changed, runtime/dos.c), so no spelling is preferred for them."""
        self.files({'DSUN_STRINGS.TXT': 1, 'dsun_strings.txt': 2})

        def check():
            with self.assertRaises(build_game.BuildError) as stopped:
                build_game.find(str(self.game), 'DSUN_STRINGS.TXT', exact_wins=False)
            self.assertIn('DSUN_STRINGS.TXT and dsun_strings.txt', str(stopped.exception))
        self.in_each_listing(check)

    def test_a_build_takes_the_game_s_own_program(self):
        """Shattered Lands' folder with a dsun.exe of another size beside DSUN.EXE: the build was from
        whichever came first, and stopped at "not the GOG release's" size when that was the other."""
        self.files({'DSUN.EXE': 16, 'dsun.exe': 5})

        def check():
            with mock.patch.dict(build_game.SIZES, {'ds1': 16}), mock.patch.object(build_game, 'say', lambda text: None), \
                    mock.patch.object(build_game, 'run', side_effect=Stop) as run, self.assertRaises(Stop):
                build_game.build('ds1', str(self.game), str(self.root / 'ds1'))
            self.assertEqual(run.call_args.args[0][:2], ['build_image.py', str(self.game / 'DSUN.EXE')])
        self.in_each_listing(check)

    def test_a_build_stops_at_two_translations(self):
        self.files({'DSUN.EXE': 16, 'DSUN_STRINGS.TXT': 1, 'dsun_strings.txt': 2})

        def check():
            with mock.patch.dict(build_game.SIZES, {'ds1': 16}), mock.patch.object(build_game, 'say', lambda text: None), \
                    mock.patch.object(build_game, 'run', return_value=''), mock.patch.object(build_game, 'seed', return_value='known'), \
                    self.assertRaises(build_game.BuildError) as stopped:
                build_game.build('ds1', str(self.game), str(self.root / 'ds1'))
            self.assertIn('DSUN_STRINGS.TXT and dsun_strings.txt', str(stopped.exception))
        self.in_each_listing(check)


class OverAnOlderBuild(unittest.TestCase):
    """The mod's game built over the folder an older release made, whose overlays lay elsewhere. The old entries in them
    were kept, fell inside other instructions, and stopped Shattered Lands' build at "unresolved reference to 'cpu_lar'"
    (3.0.6 put over 3.0.4, 2026-12-30)."""

    GAME, OLD, OLD_INSIDE = '12340', '94400', '94410'     # in the game's own code; in an overlay of the older build's

    def lists_built_from(self, old_floor, new_floor):
        """What the finder is given of the older build's lists, its first overlay at OLD_FLOOR and now at NEW_FLOOR."""
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            out, plain, mod = root / 'ds1o', root / 'plain', root / 'mod'
            for d in (out, plain, mod / 'dos', mod / 'dsloader'):
                d.mkdir(parents=True)
            for f in ('dos/DSUNLOG.EXE', 'dos/DSCLOG.EXE', 'dsloader/launch.py'):
                (mod / f).write_text('new')

            def layout(d, floor, video=0xC8000):
                places = [{'index': 0, 'seg': floor >> 4, 'size': 0x1000}, {'index': 1, 'seg': video >> 4, 'size': 0x1000},
                          {'index': 2, 'seg': None, 'size': 0}]
                (d / 'layout.json').write_text(json.dumps({'layout_format': build_game.FORMAT, 'modules': places,
                                                           'mod': {'stamp': 'new'}, 'tsr': {'stamp': 'new'}}))
            layout(out, old_floor)
            layout(plain, 0xC0000)
            (plain / 'misses.txt').write_text('23450\nC0020\n')
            (out / 'misses.txt').write_text(f'{self.GAME}\n{self.OLD}\nC8010\n')
            (out / 'inside.txt').write_text(f'{self.GAME} 12300\n{self.OLD_INSIDE} {self.OLD}\nC8012 C8010\n')
            (out / 'built-from.txt').write_text(f'format={build_game.FORMAT}\ncode=1\nhelper=1 00000000\n')
            (out / build_game.module_name()).write_text('the older module')
            got = {}

            def run(args, step=None):
                if args[0] == 'build_image.py':
                    layout(out, new_floor)
                elif args[0] == 'find_funcs.py':
                    for f in ('misses', 'inside'):
                        got[f] = [x.split()[0] for x in (out / f'{f}.txt').read_text().splitlines()]
                    raise Stop
            with mock.patch.object(build_game, 'run', run), mock.patch.object(build_game, 'say', lambda text: None), \
                    mock.patch.object(build_game, 'plain_lists', return_value=str(plain)), \
                    mock.patch.object(build_game, 'seed', return_value='known'), \
                    mock.patch.object(build_game, 'helper_seeds', return_value=0), self.assertRaises(Stop):
                build_game.build('ds1o', str(root), str(out), str(mod / 'dos'))
            return got

    def test_entries_in_overlays_that_moved_are_dropped(self):
        for old_floor, new_floor in ((0x94360, 0x94260), (0x94360, 0x95200)):   # (moved down, and up past the old entries)
            with self.subTest(old=hex(old_floor), new=hex(new_floor)):
                got = self.lists_built_from(old_floor, new_floor)
                self.assertEqual(got['inside'], [self.GAME])
                # (the game's own entry, the plain game's, and the plain game's overlay entry where the overlay is now)
                self.assertEqual(got['misses'], [self.GAME, '23450', f'{new_floor + 0x20:05X}'])


if __name__ == '__main__':
    unittest.main()
