"""The Obsidian Edition found beside the program under its release zip's own name, as unzipping it makes it
(Windows' Extract All puts the zip's folder in another of the same name).

Needs the module-free executable in DS_METER_EXE (as test_prepare.py does).
"""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

EXE = os.environ.get('DS_METER_EXE')
TOOLS = Path(__file__).resolve().parents[2] / 'tools'
sys.path.insert(0, str(TOOLS))
import carry_mod  # noqa: E402

LOADER = "import json, sys\njson.dump(sys.argv[1:], open('called.json', 'w'))\n"
MINE = {'settings.json': '{"mine": 1}', 'settings.json.bad1': 'x', 'Named saves/a/SAVE01.SAV': 's', 'Journal/one.json': 'j',
        'Named saves (Wake of the Ravager)/b/SAVE02.SAV': 'w', 'dos/RAVITEMS.GFF': 'items', 'dos/sl-area-items.json': 'slots', 'areas/sl/mine.json': 'm', 'areas/wotr/mine.json': 'n',
        'area-test-saves/made-in-test/SAVE01.SAV': 't'}
ZIP = 'Dark-Sun-Shattered-Lands-Obsidian-Edition-'


@unittest.skipUnless(EXE, 'needs module-free dsun')
class ModBeside(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve() / 'games'                   # (it looks two folders up from its own)
        self.root.mkdir()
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
        for at in ((ZIP + '3.0.0',), (ZIP + '3.0.0', ZIP + '3.0.0'), ('darksun-recompiled', ZIP + '3.0.0')):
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
        mine = self.mod(ZIP + '3.0.0')
        for tag in ('ds1o', 'ds2o'):
            self.assertEqual(self.found(tag, cwd=self.root / 'a download'), mine)

    def test_the_newest_version_is_taken(self):
        for version in ('2.21.10', '2.21.9', '2.9.12'):
            self.mod(ZIP + version)
        self.assertEqual(self.found('ds1o'), self.root / (ZIP + '2.21.10'))

    def test_a_newer_version_unzipped_later_is_taken(self):
        self.mod(ZIP + '2.21.10')
        self.assertEqual(self.found('ds1o'), self.root / (ZIP + '2.21.10'))
        self.mod(ZIP + '3.0.0')
        for tag in ('ds1o', 'ds2o'):
            self.assertEqual(self.found(tag, again=True), self.root / (ZIP + '3.0.0'), tag)

    def test_a_folder_named_in_dsun_ini_is_kept(self):
        self.mod(ZIP + '3.0.0')
        mine = self.mod('elsewhere', ZIP + '2.21.10')
        (self.program / 'dsun.ini').write_text(f'mod={mine}\n')
        self.assertEqual(self.found('ds1o', again=True), mine)

    def test_a_second_download_s_folder(self):
        """The browser names a zip it has already "... (1).zip", and Extract All its folder so; the one in it has the plain name."""
        for copy in (' (1)', ' - Copy', '(1)'):
            root = self.mod(ZIP + '2.21.8' + copy, ZIP + '2.21.8')
            self.assertEqual(self.found('ds1o'), root, copy)
            shutil.rmtree(root.parent)

    # ---- an older one than the program's own
    def versions(self, old='2.21.7', own='3.0.0', files=MINE, at=()):
        """The program's own mod, version OWN, and OLD under its zip's name with FILES of the player's."""
        mods = (self.mod(*at, ZIP + old), old), (self.mod('darksun-recompiled', 'obsidian-edition'), own)
        for root, version in mods:
            (root / 'dsloader' / '__main__.py').write_text(LOADER)
            (root / 'dsloader' / '__init__.py').write_text(f'"""The Loader."""\n\n__version__ = "{version}"  # (the release)\n')
        for name, text in files.items():
            (mods[0][0] / name).parent.mkdir(parents=True, exist_ok=True)
            (mods[0][0] / name).write_text(text)
        (mods[1][0] / 'SOURCE.txt').write_text('ours')
        return mods[0][0], mods[1][0]

    def pick(self, *args, tools=True, pick=0):
        """The picker with no window to be had: it takes the lit button, and a question's first one. Its log."""
        if tools and not (self.program / 'builder').exists():
            shutil.copytree(TOOLS, self.program / 'builder' / 'tools', ignore=shutil.ignore_patterns('__pycache__'))
            shutil.copytree(TOOLS.parent / 'runtime', self.program / 'builder' / 'runtime')
        ini = self.program / 'dsun.ini'
        kept = [l for l in ini.read_text().splitlines() if not l.startswith('pick=')] if ini.exists() else []
        ini.write_text(''.join(l + '\n' for l in kept + [f'pick={pick}']))
        env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'RECOMPLAUNCHER_DATA')}
        env.update(PYTHON=sys.executable, DISPLAY=':0', SDL_VIDEODRIVER='missing-test-driver', HOME=str(self.root))
        run = subprocess.run([str(self.exe), *args], cwd=self.root, env=env, capture_output=True, text=True, timeout=60)
        self.code = run.returncode
        return run.stderr

    def carry(self, old, own):
        return carry_mod.main(['--from', str(old), '--to', str(own), '--done', os.fsencode(old).hex()])

    def here(self, root):
        return {name: (root / name).read_text() for name in MINE if (root / name).exists()}

    def test_an_older_one_is_passed_over_with_the_players_files_carried(self):
        for pick, at in ((0, ()), (1, ()), (0, ('darksun-recompiled',))):
            old, own = self.versions(at=at)
            log = self.pick(pick=pick)
            self.assertTrue((own / 'called.json').exists(), log)
            self.assertFalse((old / 'called.json').exists())
            self.assertEqual(self.here(own), MINE)
            self.assertEqual(self.here(old), MINE)
            self.assertIn('is in ' + str(old), log)
            (own / 'settings.json').write_text('{"mine": 2}')            # (asked and carried once)
            (own / 'Journal' / 'one.json').unlink()
            self.assertNotIn('is in ' + str(old), self.pick(pick=pick))
            self.assertEqual((own / 'settings.json').read_text(), '{"mine": 2}')
            self.assertFalse((own / 'Journal' / 'one.json').exists())
            self.assertEqual(self.last(), ['mod=own'])
            (self.program / 'dsun.ini').unlink()
            shutil.rmtree(old), shutil.rmtree(own)

    def last(self, *lines):
        """What dsun.ini has of the mods; with LINES, those in their place."""
        ini = self.program / 'dsun.ini'
        kept = ini.read_text().splitlines() if ini.exists() else []
        of_mods = [line for line in kept if re.match(r'(old)?mod\d*=', line)]
        if lines:
            ini.write_text(''.join(line + '\n' for line in kept if line not in of_mods) + ''.join(line + '\n' for line in lines))
        return of_mods

    def all_of(self, root):
        return {p.relative_to(root): p.read_bytes() for p in root.rglob('*') if p.is_file()}

    def played(self, root, day):
        for at in [p for p in root.rglob('*') if p.is_file()] + [p for p in root.rglob('*') if p.is_dir()]:
            os.utime(at, (day * 86400,) * 2)

    def several(self):
        """Three old ones, the one last played first, and the program's own. The folders' own dates say otherwise: a move makes them new."""
        campaign, own = self.versions(old='2.20.0', files={**MINE, 'Journal/journal.jsonl': 'the campaign'})
        tried, _ = self.versions(files={'settings.json': 'tried', 'Named saves/tried.sav': 'tried', 'Journal/journal.jsonl': 'ten lines'})
        copy, _ = self.versions(files={'settings.json': 'copy', 'Journal/journal.jsonl': 'ten lines'}, at=('darksun-recompiled',))
        for root, day in ((campaign, 20003), (tried, 20002), (copy, 20001)):
            self.played(root, day)
        os.utime(copy / 'Journal', (20009 * 86400,) * 2)
        os.utime(copy / 'Named saves' if (copy / 'Named saves').exists() else copy, (20009 * 86400,) * 2)
        return campaign, tried, copy, own

    def noted(self, own, *olds):
        lines = (own / 'carried-over.txt').read_text().splitlines()
        return [any(line.partition(' ')[2] == str(old) for line in lines) for old in olds]

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_the_player_says_which_of_several_is_theirs(self):
        """Daaki, 2026-12-26: only that one is copied, or starts, and the others aren't asked about again."""
        olds = campaign, tried, copy, own = self.several()
        kept = [self.all_of(old) for old in olds[:3]]
        self.pick(tools=True, pick=3)                                    # (the program's tools put beside it)
        log = self.in_a_window(own, [('[picker] up', ['Return']), ('is in ' + str(copy), ['Down', 'Return']), ('[list] ', ['Return'])])
        self.assertIn(f'[list] {tried}\n', log)
        self.assertEqual([log.index('is in ' + str(old)) for old in olds[:3]], sorted(log.index('is in ' + str(old)) for old in olds[:3]))
        self.assertEqual(((own / 'settings.json').read_text(), (own / 'Named saves/tried.sav').read_text()), ('tried', 'tried'))
        self.assertEqual([p.name for p in own.rglob('Older version*')], [])
        self.assertFalse((own / 'Named saves/a').exists())
        self.assertEqual(self.noted(own, campaign, tried, copy), [True] * 3)
        self.assertEqual([self.all_of(old) for old in olds[:3]], kept)
        self.assertNotIn(' is in ', self.pick())

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_enter_held_down_answers_one_question(self):
        """It answered the next ones too, before anybody saw them: SDL forgets the keys that are down as a window goes."""
        campaign, tried, copy, own = self.several()
        self.pick(tools=True, pick=3)
        log = self.in_a_window(own, [('[picker] up', ['hold Return']), ('is in ' + str(copy), ['Down', 'hold Return']), ('[list] ', ['Return'])])
        self.assertEqual([('[list] ' in text, '[ask] ' in text) for text in self.held], [(False, False)] * 2)     # (an answer is told as its key is let go)
        self.assertIn(f'[list] {tried}\n', log)

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_the_old_version_that_starts_is_the_one_picked(self):
        campaign, tried, copy, own = self.several()
        self.pick(tools=True, pick=3)
        self.in_a_window(copy, [('[picker] up', ['Return']), ('is in ' + str(copy), ['Up', 'Return']), ('[list] ', ['Left', 'Left', 'Return'])])
        self.assertIn(f'mod={copy}\n', (self.program / 'dsun.ini').read_text())
        self.assertEqual([(old / 'called.json').exists() for old in (campaign, tried, own)], [False] * 3)
        self.assertFalse((own / 'carried-over.txt').exists())

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_start_fresh_copies_nothing_and_asks_once(self):
        """Daaki, 2027-01-01: there was no way to play the new version without copying. Both boxes have a button for it now."""
        for of_several in (True, False):
            if of_several:
                olds = self.several()
                after, keys = str(olds[2]), ['Tab', 'Tab', 'Return']     # (from the rows: Back, then Start fresh)
            else:
                olds = self.versions()
                after, keys = str(olds[0]), ['Left', 'Return']
            *olds, own = olds
            kept = [self.all_of(old) for old in olds]
            self.pick(pick=3)                                            # (the program's tools put beside it)
            log = self.in_a_window(own, [('[picker] up', ['Return']), ('is in ' + after, keys)])
            self.assertIn('] Start fresh\n', log)
            self.assertEqual((self.here(own), [p.name for p in own.rglob('Older version*')]), ({}, []))
            self.assertEqual([self.all_of(old) for old in olds], kept)
            self.assertEqual((self.noted(own, *olds), self.last()), ([True] * len(olds), ['mod=own']))
            (own / 'called.json').unlink()
            self.assertNotIn(' is in ', self.pick())
            self.assertEqual(self.started(own, *olds), [True] + [False] * len(olds))
            (own / 'carried-over.txt').unlink()                          # (as docs/PLAYING.md has it, to copy them later)
            (own / 'settings.json').write_text('new')
            self.assertIn(f'is in {olds[0]}', self.pick())
            self.assertEqual(((own / 'settings.json').read_text(), (own / 'Older version - settings.json').read_text()), ('new', MINE['settings.json']))
            self.assertEqual((own / 'Named saves/a/SAVE01.SAV').read_text(), 's')
            (self.program / 'dsun.ini').unlink()
            for root in (own, *olds):
                shutil.rmtree(root)

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_start_fresh_in_the_player_s_own_newer_one(self):
        """With files of theirs in it, only the folders that dsun.ini names are looked at: the old one, never started from here, is named."""
        old = self.version('2.21.7', ZIP + '2.21.7', files=MINE)
        new = self.version('3.1.0', ZIP + '3.1.0')
        self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        self.pick(pick=3)
        self.in_a_window(new, [('[picker] up', ['Return']), (f'is in {old}', ['Left', 'Return'])])
        self.assertEqual((self.here(new), self.last()), ({}, [f'mod={new}', f'mod2={old}']))
        (new / 'Named saves').mkdir()
        (new / 'Named saves/one.sav').write_text('new')
        self.assertNotIn(' is in ', self.pick())
        (new / 'carried-over.txt').unlink()
        self.assertIn(f'is in {old}', self.pick())
        self.assertTrue((new / 'settings.json').exists())

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_an_old_one_with_saves_to_put_back_starts_before_anything_is_asked(self):
        """A map's test was cut short there: the game's folder has the test's saves, and the player's are in the old mod's. Also in one
        that the player was asked about before."""
        pending = 'area-test-saves/saves.json'
        for before in (False, True):
            campaign, tried, copy, own = olds = self.several()
            self.pick(pick=3)
            if before:
                self.in_a_window(own, [('[picker] up', ['Return']), ('is in ' + str(copy), ['Tab', 'Tab', 'Return'])])
                self.assertEqual(self.noted(own, campaign, tried, copy), [True] * 3)
                (own / 'called.json').unlink()
            noted = (own / 'carried-over.txt').read_text() if before else None
            kept = self.here(own), self.last()
            (tried / 'area-test-saves').mkdir(exist_ok=True)
            (tried / pending).write_text('{}')
            log = self.in_a_window(tried, [('[picker] up', ['Return']), ("The game has the saves from that test", ['Return'])])
            self.assertIn('] Old version\n', log)
            self.assertNotIn('[list]', log)
            self.assertEqual(self.started(own, campaign, tried, copy), [False, False, True, False])
            self.assertEqual((self.here(own), self.last()), kept)
            self.assertEqual((own / 'carried-over.txt').read_text() if before else (own / 'carried-over.txt').exists() or None, noted)
            (tried / pending).unlink()                                   # (its Loader put them back)
            log = self.pick()
            self.assertEqual(' is in ' in log, not before)
            self.assertEqual(self.started(own, tried), [True, False])
            (self.program / 'dsun.ini').unlink()
            for root in olds:
                shutil.rmtree(root)

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_so_does_one_of_the_same_version(self):
        """In another folder, with nothing else of the player's in it."""
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        other = self.version('3.0.0', ZIP + '3.0.0', files={'settings.json': '{}', 'area-test-saves/saves.json': '{}'})
        self.pick(pick=3)
        self.last('mod=own')
        log = self.in_a_window(other, [('[picker] up', ['Return']), ("The game has the saves from that test", ['Return'])])
        self.assertIn('] Other one\n', log)
        self.assertEqual((self.started(own, other), self.last()), ([False, True], ['mod=own']))

    def test_with_nobody_to_say_which_the_others_are_asked_about_yet(self):
        campaign, tried, copy, own = self.several()
        log = self.pick()
        self.assertTrue((own / 'called.json').exists(), log)
        self.assertEqual(self.here(own), MINE)
        self.assertEqual(self.noted(own, campaign, tried, copy), [True, False, False])
        log = self.pick()
        self.assertEqual([f'is in {old}' in log for old in (campaign, tried, copy)], [False, True, True])

    @unittest.skipUnless(sys.platform == 'linux' and shutil.which('cc'), 'needs a C compiler')
    def test_a_drive_that_fails(self):
        """For one look, it is looked at again; for good, the player is told: an old version was passed over, or started itself."""
        old, own = self.versions()
        shim = self.root / 'fail.so'
        source = self.root / 'fail.c'
        source.write_text(r'''
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int left = -1;
static int fails(const char *at)     /* the first FAIL_N looks at a path that ends in FAIL_AT */
{
    const char *end = getenv("FAIL_AT");
    if (left < 0) left = atoi(getenv("FAIL_N"));
    if (!at || !left || strlen(at) < strlen(end) || strcmp(at + strlen(at) - strlen(end), end)) return 0;
    left--;
    errno = EIO;
    return 1;
}
#define REAL(name) ((__typeof__(&name))dlsym(RTLD_NEXT, #name))
int stat(const char *at, struct stat *st) { return fails(at) ? -1 : REAL(stat)(at, st); }
DIR *opendir(const char *at) { return fails(at) ? NULL : REAL(opendir)(at); }
FILE *fopen(const char *at, const char *how) { return fails(at) ? NULL : REAL(fopen)(at, how); }
''')
        subprocess.run(['cc', '-shared', '-fPIC', '-o', str(shim), str(source), '-ldl'], check=True)
        for at in (f'{old.name}/dsloader/__main__.py', f'{old.name}/dsloader/__init__.py', 'obsidian-edition/dsloader/__init__.py', '/../', 'SOURCE.txt',
                   'carried-over.txt'):
            with mock.patch.dict(os.environ, LD_PRELOAD=str(shim), FAIL_AT=at):
                os.environ['FAIL_N'] = '1000000'
                log = self.pick()
                self.assertIn("can't be read (error", log, at)
                self.assertFalse((own / 'called.json').exists() or (old / 'called.json').exists(), (at, log))
                os.environ['FAIL_N'] = '1'
                log = self.pick()
            self.assertIn(f'is in {old}', log, at)
            self.assertEqual(((own / 'called.json').exists(), (old / 'called.json').exists(), self.here(own)), (True, False, MINE), (at, log))
            shutil.rmtree(own)
            self.versions()

    def test_an_older_one_wherever_it_is_never_starts_unasked(self):
        """#442: the layout the docs show (each release in a folder of its own), a folder renamed, one called obsidian-edition, the
        mod's own folder with the program in it, and a line that an earlier release wrote in dsun.ini: the new one started with
        nothing of the player's, or the old one did, and nothing was said."""
        def moved(to, program=None):
            """The old mod at TO, and the program's folder at PROGRAM, both from the folder of games."""
            old, own = self.versions()
            self.pick()                                                  # (the program's tools put beside it)
            shutil.rmtree(own)
            old, own = self.versions()
            games = self.root / 'games'
            if program and Path(program).parts[0] == Path(to).parts[0]:
                shutil.copytree(old, games / to)
            shutil.copytree(self.program, games / (program or 'darksun-recompiled'), dirs_exist_ok=True)
            if not (games / to).exists():
                shutil.copytree(old, games / to)
            shutil.rmtree(old)
            return games / to
        away = self.program, self.exe
        for to, program, ini in ((ZIP + '2.21.7', '0.3.0/darksun-recompiled', ''),
                                 (ZIP + '2.21.7', '0.3.0/darksun-recompiled-windows/darksun-recompiled', ''),
                                 ('My Mod', None, ''), ('My Mod', '0.3.0/darksun-recompiled', ''), ('My Mod/My Mod', None, ''),
                                 ('obsidian-edition', None, ''), ('darksun-recompiled/mod', None, ''),
                                 ('My Mod', 'My Mod/darksun-recompiled', ''), ('elsewhere/deep/down/mine', None, 'mod')):
            for args in ((), ('--obsidian',)):
                self.program, self.exe = away
                old = moved(to, program)
                self.program = self.root / 'games' / (program or 'darksun-recompiled')
                self.exe = self.program / self.exe.name
                own = self.program / 'obsidian-edition'
                (self.program / 'dsun.ini').write_text(f'mod={old}\n' if ini else '')
                log = self.pick(*args, *(['--game', str(self.program / 'game/ds1')] if args else []))
                self.assertIn(f'is in {old}\n', log, (to, program))
                self.assertEqual(((own / 'called.json').exists(), (old / 'called.json').exists(), self.here(own)), (True, False, MINE), (to, program, log))
                self.assertNotIn(' is in ', self.pick(*args, *(['--game', str(self.program / 'game/ds1')] if args else [])))
                shutil.rmtree(self.root / 'games')
        self.program, self.exe = away

    def test_obsidian_from_inside_the_player_s_own_mod_folder(self):
        """Under a name of its own: --obsidian started the program's mod with nothing of the player's, and said nothing."""
        old, _ = self.versions(at=('mine',))
        root = self.root / 'mine'
        for name in os.listdir(old):
            shutil.move(old / name, root / name)
        old.rmdir()
        self.pick()                                                      # (the program's tools put beside it)
        shutil.move(self.program, root / 'program')
        self.program, self.exe = root / 'program', root / 'program' / self.exe.name
        own = self.program / 'obsidian-edition'
        for name in ('called.json', 'carried-over.txt'):
            (own / name).unlink(missing_ok=True)
        log = self.pick('--obsidian', '--game', str(self.program / 'game/ds1'))
        self.assertIn(f'is in {root}\n', log)
        self.assertEqual(self.here(own), MINE)
        self.assertTrue((own / 'called.json').exists(), log)

    def test_the_exit_code_says_that_nothing_started(self):
        old, own = self.versions()
        shutil.rmtree(old / 'Journal')
        (old / 'Journal').symlink_to(self.root / 'drive')
        self.pick('--obsidian', '--game', str(self.program / 'game/ds1'))
        self.assertEqual(self.code, 1)

    def test_a_folder_of_its_own_around_each_zip_s(self):
        """Windows' Extract All makes one: the old mod is two folders up."""
        self.exe.unlink()
        inner = self.program / 'darksun-recompiled'
        inner.mkdir()
        shutil.move(self.program / 'game', inner / 'game')
        shutil.copy2(EXE, inner / self.exe.name)
        for lib in Path(EXE).parent.glob('*.dll'):
            shutil.copy2(lib, inner)
        old, _ = self.versions(at=(ZIP + '2.21.7',))
        own = inner / 'obsidian-edition'
        shutil.move(self.program / 'obsidian-edition', own)
        self.program, self.exe = inner, inner / self.exe.name
        self.assertIn(f'is in {old}', self.pick())
        self.assertEqual(self.here(own), MINE)

    def test_a_start_straight_into_the_mod_asks_too(self):
        """--obsidian, as a shortcut or RecompLauncher has it: it started the new one with none of the player's files."""
        old, own = self.versions()
        self.pick()
        shutil.rmtree(own), shutil.rmtree(old)
        old, own = self.versions()
        run = '--obsidian', f"--game={self.program / 'game/ds1'}"
        self.assertIn(f'is in {old}', self.pick(*run))
        self.assertEqual((self.here(own), (own / 'called.json').exists()), (MINE, True))
        self.assertNotIn(' is in ', self.pick(*run))
        (own / 'called.json').unlink()
        self.last(f'mod={old}', 'oldmod=3.0.0')                          # (as after the box's Old version)
        self.pick(*run)
        self.assertEqual(((old / 'called.json').exists(), (own / 'called.json').exists()), (True, False))

    @unittest.skipIf(os.name == 'nt', 'no such names there')
    def test_a_folder_with_a_line_s_end_in_its_name(self):
        old, own = self.versions()
        odd = old.with_name(old.name + ' (my\nown)')
        os.rename(old, odd)
        self.assertIn(' is in ', self.pick())
        self.assertEqual(self.here(own), MINE)
        self.assertNotIn(' is in ', self.pick())

    def test_with_a_data_folder_they_go_to_its_copy(self):
        old, own = self.versions()
        data = self.root / 'data'
        data.mkdir()
        (data / 'dsun.ini').write_text(''.join(f"{tag}={self.program / 'game' / tag}\n" for tag in ('ds1', 'ds2')))
        self.pick('--data', str(data))
        home = data / 'obsidian-edition'
        self.assertTrue((home / 'called.json').exists(), (data / 'dsun.log').read_text())
        got = self.here(home)
        self.assertIn('"mine": 1', got.pop('settings.json'))             # (with the games' folders added)
        self.assertEqual(got, {name: text for name, text in MINE.items() if name != 'settings.json'})
        self.assertEqual(self.here(own), {})
        self.assertFalse((old / 'called.json').exists())

    def test_the_old_one_starts_when_the_files_cannot_be_copied(self):
        old, own = self.versions()
        (own / 'Journal').write_text('in the way')
        log = self.pick()
        self.assertIn("[say] Your files couldn't be copied", log)
        self.assertTrue((old / 'called.json').exists(), log)
        self.assertFalse((own / 'called.json').exists())
        self.assertNotIn('mod=', (self.program / 'dsun.ini').read_text())
        (own / 'Journal').unlink()                                       # (mended: asked again)
        self.pick()
        self.assertTrue((own / 'called.json').exists())
        self.assertEqual(self.here(own), MINE)

    def test_a_copy_that_is_noted_but_ends_with_an_error(self):
        """It is done: the old one, played once more, would keep what is saved in it then."""
        old, own = self.versions()
        shutil.copytree(TOOLS, self.program / 'builder/tools', ignore=shutil.ignore_patterns('__pycache__'))
        shutil.copytree(TOOLS.parent / 'runtime', self.program / 'builder/runtime')
        at = self.program / 'builder/tools/carry_mod.py'
        self.assertIn('    os._exit(main())', at.read_text())
        at.write_text(at.read_text().replace('    os._exit(main())', '    main()\n    os._exit(1)'))
        log = self.pick()
        self.assertTrue((own / 'called.json').exists(), log)
        self.assertFalse((old / 'called.json').exists())
        self.assertEqual(self.here(own), MINE)

    def test_files_changed_in_the_old_one_after_a_copy_that_failed_are_copied_as_they_are_now(self):
        """#395: the old one is played after a copy that failed, and the next copy kept what the first had put there."""
        old, own = self.versions()
        (own / 'areas').write_text('in the way')                         # (own maps come last: the rest was copied)
        self.assertIn("[say] Your files couldn't be copied", self.pick())
        self.assertEqual(self.here(own), {})
        self.assertEqual(sorted(p.name for p in own.rglob('*.tmp')), [])
        later = {**MINE, 'settings.json': '{"mine": 5}', 'dos/RAVITEMS.GFF': 'more items', 'Journal/one.json': 'j2'}
        for name, text in later.items():
            (old / name).write_text(text)
        (own / 'areas').unlink()
        self.pick()
        self.assertEqual(self.here(own), later)
        self.assertTrue((own / 'called.json').exists())
        self.assertEqual(sorted(p.name for p in own.rglob('*.tmp')), [])

    def cut_off(self, old, own):
        """A copy that stopped as the files were given their names: four of them were."""
        real, named = carry_mod.Own.name, []

        def stops(file, to):
            if len(named) == 4:
                raise KeyboardInterrupt
            real(file, to)
            named.append(to)
        carry_mod.Own.name = stops
        carry_mod.Own.close, close = lambda file: None, carry_mod.Own.close
        try:
            with self.assertRaises(KeyboardInterrupt):
                self.carry(old, own)
        finally:
            carry_mod.Own.name, carry_mod.Own.close = real, close
        self.assertEqual(len(self.here(own)), 4)

    def test_a_copy_cut_off_is_asked_about_again(self):
        """The new one starts only with all the files, and none is there twice."""
        old, own = self.versions()
        self.cut_off(old, own)
        log = self.pick()
        self.assertIn('is in ' + str(old), log)
        self.assertEqual(self.here(own), MINE)
        self.assertEqual(list(own.rglob('Older version*')), [])
        self.assertTrue((own / 'called.json').exists(), log)
        self.assertNotIn('is in ' + str(old), self.pick())

    @unittest.skipIf(os.name == 'nt', 'links are for administrators there')
    def test_saves_on_a_drive_that_is_off(self):
        """#424: neither starts, and once the drive is back the new one gets them."""
        old, own = self.versions()
        os.rename(old / 'Named saves', self.root / 'drive-off')
        (old / 'Named saves').symlink_to(self.root / 'drive')
        log = self.pick()
        self.assertIn("[say] Some of your files can't be reached", log)
        self.assertFalse((own / 'called.json').exists() or (old / 'called.json').exists(), log)
        self.assertEqual(self.here(own), {})
        os.rename(self.root / 'drive-off', self.root / 'drive')
        self.pick()
        self.assertEqual(self.here(own), MINE)
        self.assertTrue((own / 'called.json').exists())

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_start_anyway(self):
        """The new one starts with all but what is on the drive that is off, and the next start asks again."""
        old, own = self.versions()
        shutil.rmtree(old / 'Journal')
        (old / 'Journal').symlink_to(self.root / 'drive')
        self.pick()                                                      # (the program's tools put beside it)
        self.assertEqual(self.here(own), {})
        self.in_a_window(own, [('[picker] up', ['Return']), ('is in ' + str(old), ['Return']), ("can't be reached:", ['Left', 'Return'])])
        self.assertFalse((old / 'called.json').exists())
        self.assertEqual(self.here(own), {name: text for name, text in MINE.items() if name != 'Journal/one.json'})
        self.assertIn('is in ' + str(old), self.pick())

    def in_a_window(self, starts, steps):
        """The program in a window of its own: for each of STEPS, once its log has the first, the keys after it are pressed. Its log, once
        the mod in STARTS has started."""
        r, w = os.pipe()
        x = subprocess.Popen(['Xvfb', '-displayfd', str(w), '-screen', '0', '1280x800x24', '-nolisten', 'tcp'],
                             pass_fds=(w,), stderr=subprocess.DEVNULL)
        self.addCleanup(x.wait)
        self.addCleanup(x.terminate)
        os.close(w)
        with os.fdopen(r) as number:
            display = ':' + number.readline().strip()
        env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'RECOMPLAUNCHER_DATA')}
        env.update(PYTHON=sys.executable, DISPLAY=display, SDL_VIDEODRIVER='x11', HOME=str(self.root))
        ini = self.program / 'dsun.ini'
        ini.write_text(''.join(l + '\n' for l in ini.read_text().splitlines() if not l.startswith('pick=')))
        log = self.root / 'log.txt'
        with open(log, 'w') as f:
            p = subprocess.Popen([str(self.exe)], cwd=self.root, env=env, stdout=f, stderr=f)
        self.addCleanup(p.wait)
        self.addCleanup(p.kill)

        def tool(*args):
            return subprocess.run(['xdotool', *args], env=env, capture_output=True, text=True).stdout
        end, held = time.time() + 40, []
        self.held = held
        for after, keys in steps:
            while after not in log.read_text() and time.time() < end:
                time.sleep(0.1)
            size = log.stat().st_size
            while log.stat().st_size == size and time.time() < end:      # (a window just made may miss them all)
                time.sleep(1)
                for key in keys:
                    if key.startswith('hold '):
                        tool('keydown', key[5:])
                        time.sleep(2)
                        held.append(log.read_text())
                        tool('keyup', key[5:])
                    else:
                        tool('key', key)
                    time.sleep(0.1)
                time.sleep(0.5)
        while not (starts / 'called.json').exists() and time.time() < end:
            time.sleep(0.1)
        self.assertTrue((starts / 'called.json').exists(), log.read_text())
        return log.read_text()

    def test_with_a_data_folder_the_new_one_s_own_maps_come_first(self):
        """Or the copy there of the mod that came with the program went over the player's map of the same name."""
        old, own = self.versions()
        (own / 'areas/sl').mkdir(parents=True)
        (own / 'areas/sl/mine.json').write_text('the new release has one of that name')
        data = self.root / 'data'
        data.mkdir()
        (data / 'dsun.ini').write_text(''.join(f"{tag}={self.program / 'game' / tag}\n" for tag in ('ds1', 'ds2')))
        self.pick('--data', str(data))
        maps = data / 'obsidian-edition/areas/sl'
        self.assertEqual({at.name: at.read_text() for at in maps.iterdir()},
                         {'mine.json': 'the new release has one of that name', 'Older version - mine.json.kept': 'm'})

    def test_an_old_one_that_is_playing_is_to_be_closed_first(self):
        old, own = self.versions(files={**MINE, 'game.lock': '1 the Loader\n'})
        with open(old / 'game.lock', 'r+b') as f:
            self.assertTrue(carry_mod.lock(f.fileno(), 5))
            log = self.pick()
        self.assertIn('[say] Close the old version first', log)
        self.assertFalse((own / 'called.json').exists() or (old / 'called.json').exists(), log)
        self.assertEqual(self.here(own), {})
        self.pick()
        self.assertEqual(self.here(own), MINE)

    def test_the_old_one_puts_back_the_saves_of_a_map_s_test_first(self):
        """#396: the area editor's test was cut short in the old one, and the player's own saves wait in its folder."""
        old, own = self.versions(files={**MINE, 'area-test-saves/0.sav': 'mine', 'area-test-saves/saves.json': '{}'})
        log = self.pick()
        self.assertIn('[say] The old version has to finish first', log)
        self.assertTrue((old / 'called.json').exists() and not (own / 'called.json').exists(), log)
        self.assertEqual(self.here(own), {})
        self.assertNotIn('mod=', (self.program / 'dsun.ini').read_text())
        for name in ('0.sav', 'saves.json'):                             # (as its Loader does)
            (old / 'area-test-saves' / name).unlink()
        self.pick()
        self.assertTrue((own / 'called.json').exists())
        self.assertEqual(self.here(own), MINE)

    def test_a_file_there_under_a_name_with_new_after_it_is_left(self):
        """#399"""
        old, own = self.versions()
        (own / 'Journal').mkdir()
        (own / 'Journal' / 'one.json.new').write_text('mine')
        self.assertEqual(self.carry(old, own), 0)
        self.assertEqual((own / 'Journal' / 'one.json.new').read_text(), 'mine')
        self.assertEqual(self.here(own), MINE)

    def test_every_2_is_older_than_3_0_0(self):
        """By its first number, however high the others are: asked about, and not started over the program's own."""
        for version in ('2.21.7', '2.22.0', '2.100.0'):                  # (2.22.0: the name of 3.0.0's test builds)
            old, own = self.versions(version)
            log = self.pick()
            self.assertIn(f'the Obsidian Edition 3.0.0 is to start; {version} is in {old}\n', log)
            self.assertEqual(((own / 'called.json').exists(), (old / 'called.json').exists(), self.here(own)), (True, False, MINE), version)
            (self.program / 'dsun.ini').unlink()
            shutil.rmtree(old), shutil.rmtree(own)

    def test_one_as_new_or_named_in_dsun_ini_is_the_players(self):
        for version in ('3.0.0', '3.0.1', '3.100.0'):
            old, own = self.versions(version)
            self.pick()
            self.assertTrue((old / 'called.json').exists(), version)
            self.assertEqual(self.found('ds1o'), old, version)
            shutil.rmtree(old), shutil.rmtree(own)
        old, own = self.versions()
        self.assertEqual(self.found('ds1o'), own)
        (self.program / 'dsun.ini').write_text(f'mod={old}\noldmod=3.0.0\n')
        self.pick()
        self.assertTrue((old / 'called.json').exists())
        self.assertEqual(self.here(own), {})
        (own / 'dsloader' / '__init__.py').write_text('__version__ = "3.1.0"\n')     # (the next release asks again)
        self.assertIn(' is in ', self.pick())

    def test_a_file_there_already_is_kept_and_a_cut_copy_leaves_none(self):
        old, own = self.versions(files={**MINE, 'Journal/x.lock': 'l', 'crash-logs/a.log': 'c', 'dos/DSUNLOG.EXE': 'old'})
        (own / 'settings.json').write_text('new')
        self.assertEqual(self.carry(old, own), 0)
        self.assertEqual(self.here(own), {**MINE, 'settings.json': 'new'})
        self.assertFalse((own / 'Journal' / 'x.lock').exists() or (own / 'crash-logs').exists())
        self.assertEqual((own / 'dos' / 'DSUNLOG.EXE').read_text(), 'x')
        (own / 'Journal' / 'one.json').unlink()
        (own / 'carried-over.txt').unlink()
        real, carry_mod.Own.name = carry_mod.Own.name, lambda *a: (_ for _ in ()).throw(OSError('full'))
        try:
            self.assertEqual(self.carry(old, own), 1)
        finally:
            carry_mod.Own.name = real
        self.assertEqual(list((own / 'Journal').iterdir()), [])

    def version(self, version, *at, files={}, source=False):
        """A mod of that VERSION at AT, with FILES of the player's. SOURCE: it came with a release of the program."""
        root = self.mod(*at)
        for name in ('DSUNLOG.EXE', 'DSUNLOG2.EXE'):                     # (the Loader makes them for the first game)
            (root / 'dos' / name).unlink()
        (root / 'dsloader' / '__main__.py').write_text(LOADER)
        (root / 'dsloader' / '__init__.py').write_text(f'__version__ = "{version}"\n')
        if source:
            (root / 'SOURCE.txt').write_text('ours')
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)
        return root

    def ways(self):
        """The picker, and a start straight into the mod: what they start is the same."""
        return (), ('--obsidian', f"--game={self.program / 'game/ds1'}")

    def started(self, *roots):
        """Which of ROOTS did, since the last look."""
        did = [(root / 'called.json').exists() for root in roots]
        for root in roots:
            (root / 'called.json').unlink(missing_ok=True)
        return did

    def test_the_same_version_unzipped_too_is_no_empty_start(self):
        """The one that was started last goes on, whatever else has that version (9R2). One with a Journal or saves is asked about once."""
        for way in self.ways():
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            self.pick(*way)
            self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', files={'Journal/journal.jsonl': 'months', 'settings.json': 'mine'})
            second = self.version('3.0.0', ZIP + '3.0.0', files={'settings.json': '{}'})
            self.assertEqual(self.started(own, second), [True, False])
            for _ in range(2):
                self.assertNotIn(' is in ', self.pick(*way))
                self.assertEqual((self.started(own, second), self.last()), ([True, False], ['mod=own']), way)
            self.version('3.0.0', ZIP + '3.0.0', files={'Named saves/one.sav': 'its own'})
            self.assertIn(f'is in {second}', self.pick(*way))
            self.assertEqual((self.started(own, second), (own / 'Named saves/one.sav').read_text()), ([True, False], 'its own'))
            self.assertNotIn(' is in ', self.pick(*way))
            (self.program / 'dsun.ini').unlink()
            for root in (own, second):
                shutil.rmtree(root)

    def test_a_newer_one_with_things_in_it_never_starts_unasked(self):
        """The player's own folder, updated in place, over months in the program's own (9R1): those come too, though it has files under
        their names, and also if they were copied there once before. If they aren't, the next start asks again."""
        for way in self.ways():
            mine = self.version('2.21.7', 'obsidian-edition', files={'Journal/journal.jsonl': 'spring'})
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            self.pick(*way)
            self.assertEqual((self.started(own, mine), self.last()), ([True, False], ['mod=own']))
            (own / 'Journal/journal.jsonl').write_text('months')
            self.version('3.1.0', 'obsidian-edition')
            (mine / 'carried-over.txt').write_text(f'3.0.0 {own}\n')
            log = self.pick(*way)
            self.assertIn(f'is in {own}', log)
            self.assertEqual({at.name: at.read_text() for at in (mine / 'Journal').iterdir()},
                             {'journal.jsonl': 'spring', 'Older version - journal.jsonl': 'months'}, log)
            self.assertEqual((self.started(own, mine), self.last()), ([False, True], [f'mod={mine}']))
            self.assertNotIn(' is in ', self.pick(*way))
            self.assertEqual(self.started(own, mine), [False, True])
            self.last('mod=own')
            (own / 'settings.json').write_text('later')
            os.mkdir(mine / 'settings.json')                             # (it can't be copied)
            shutil.move(mine / 'Journal', self.root / 'kept')
            (mine / 'Journal').write_text('a file')
            self.pick(*way)
            self.assertEqual((self.started(own, mine), self.last()), ([True, False], ['mod=own']))
            (self.program / 'dsun.ini').unlink()
            for root in (own, mine, self.root / 'kept'):
                shutil.rmtree(root)

    def test_the_old_version_chosen_over_the_player_s_own_newer_one(self):
        """It is asked about once, not at every start (9R4), and again when a still newer one is there."""
        old = self.version('2.21.7', ZIP + '2.21.7', files=MINE)
        new = self.version('3.1.0', ZIP + '3.1.0')
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        self.last(f'mod={old}', 'oldmod=3.1.0')
        for way in self.ways():
            self.assertNotIn(' is in ', self.pick(*way))
            self.assertEqual(self.started(own, new, old), [False, False, True])
        self.version('3.2.0', 'darksun-recompiled', 'obsidian-edition')
        self.assertIn(f'is in {old}', self.pick())
        self.assertEqual((self.started(own, new, old), self.last()), ([True, False, False], ['mod=own', 'oldmod=none', f'mod2={old}']))

    def test_a_new_version_ends_what_the_old_one_was_chosen_over(self):
        """The Old version of long ago came back with the release that had the version it was chosen over (9R3)."""
        old = self.version('2.21.7', ZIP + '2.21.7', files=MINE)
        new = self.version('3.1.0', ZIP + '3.1.0')
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        self.last(f'mod={old}')                                          # (its oldmod= taken out, or another version's)
        self.pick()
        self.assertEqual((self.started(own, new, old), self.last()), ([False, True, False], [f'mod={new}', f'mod2={old}']))
        self.version('3.1.0', 'darksun-recompiled', 'obsidian-edition')
        for way in self.ways():
            self.assertNotIn(' is in ', self.pick(*way))
            self.assertEqual(self.started(own, new, old), [False, True, False])

    def test_the_program_s_own_with_and_without_a_data_folder(self):
        """Two places of one mod (9R6): what was played in the one is asked about in the other, both ways round."""
        data = self.root / 'data'
        at = '--data=' + str(data)
        for first, then in (((), (at,)), ((at,), ())):
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            places = {(): own, (at,): data / 'obsidian-edition'}
            data.mkdir()
            self.pick(*first)
            files = {'Journal/journal.jsonl': 'months', 'settings.json': 'mine'}
            for name, text in files.items():
                (places[first] / name).parent.mkdir(exist_ok=True)
                (places[first] / name).write_text(text)
            log = self.pick(*then) + (data / 'dsun.log').read_text()
            self.assertIn(f'is in {places[first]}', log)
            self.assertEqual({name: (places[then] / name).read_text() for name in files}, files, log)
            self.pick(*first)                                            # (asked about once in each: what was played in one isn't in the other)
            for way in first, then:
                (data / 'dsun.log').unlink(missing_ok=True)
                self.assertNotIn(' is in ', self.pick(*way) + ((data / 'dsun.log').read_text() if way else ''))
            shutil.rmtree(data), shutil.rmtree(own)
            (self.program / 'dsun.ini').unlink()

    def test_a_newer_one_of_the_player_s_own_gets_their_files_too(self):
        """The mod's next release, unzipped beside a program that came with an older one: that one, played, is asked about."""
        for way in self.ways():
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            new = self.version('3.1.0', ZIP + '3.1.0')
            self.assertNotIn(' is in ', self.pick(*way))                # (neither was played)
            self.assertEqual(self.started(own, new), [False, True])
            self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', files=MINE)
            self.assertIn(f'is in {own}', self.pick(*way))
            self.assertEqual((self.started(own, new), self.here(new), self.here(own)), ([False, True], MINE, MINE), way)
            (own / 'settings.json').write_text('later')
            self.assertNotIn(' is in ', self.pick(*way))
            (new / 'carried-over.txt').unlink()                          # (a copy cut off: it has files of the player's by then, and still asks)
            self.last('mod=own')
            self.assertIn(f'is in {own}', self.pick(*way))
            (self.program / 'dsun.ini').unlink()
            for root in (own, new):
                shutil.rmtree(root)

    def test_the_one_that_came_with_an_earlier_release_of_the_program(self):
        """Each release in a folder of its own, as the docs have it, or the old folder renamed beside. It has a SOURCE.txt, as ours."""
        for at in (('0.3.0', 'darksun-recompiled'), ('darksun-recompiled-old',), ('darksun-recompiled 0.3.0',)):
            for played in (True, False):
                own = self.version('3.1.0', 'darksun-recompiled', 'obsidian-edition', source=True)
                old = self.version('3.0.0', *at, 'obsidian-edition', files=MINE if played else {}, source=True)
                log = self.pick()
                self.assertEqual((f'is in {old}' in log, self.here(own)), (played, MINE if played else {}), (at, log))
                self.assertEqual(self.started(own, old), [True, False])
                shutil.rmtree(own), shutil.rmtree(self.root / at[0])

    def test_an_earlier_release_s_mod_in_a_place_of_the_player_s(self):
        """One with a SOURCE.txt was taken for the program's own: copied onto itself, and the old one started for ever."""
        own = self.version('3.1.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        old = self.version('3.0.0', 'obsidian-edition', files=MINE, source=True)
        self.assertIn(f'is in {old}', self.pick())
        self.assertEqual((self.started(own, old), self.here(own), (old / 'carried-over.txt').exists()), ([True, False], MINE, False))
        self.last(f'mod={old}', 'oldmod=3.1.0')                          # (as after the box's Old version)
        self.pick()
        self.assertEqual(self.started(own, old), [False, True])

    def test_a_folder_noted_is_asked_about_again_with_another_version_in_it(self):
        old, own = self.versions(files={'settings.json': 'spring'})
        self.pick()
        self.assertNotIn(' is in ', self.pick())
        self.version('2.21.8', ZIP + '2.21.7', files={'Named saves/later.sav': 'months'})
        self.assertIn(f'is in {old}', self.pick())
        self.assertEqual((own / 'Named saves/later.sav').read_text(), 'months')
        self.assertNotIn(' is in ', self.pick())

    def test_a_folder_that_only_dsun_ini_knows_is_not_forgotten(self):
        """Another took its line there: a mod of the player's own that the program found, or the old one they picked."""
        far = self.version('2.21.7', 'elsewhere', 'deep', 'down', 'mine', files=MINE)
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        new = self.version('3.0.1', 'obsidian-edition')
        (self.program / 'dsun.ini').write_text(f'mod={far}\n')
        self.assertIn(f'is in {far}', self.pick())
        self.assertEqual((self.started(far, own, new), self.here(new)), ([False, False, True], MINE))
        lines = (self.program / 'dsun.ini').read_text().splitlines()
        self.assertTrue(f'mod={new}' in lines and f'mod2={far}' in lines, lines)
        away = [f'mod{n}=/gone/{n}' for n in range(2, 10)]               # (nine lines were all it kept: the next folder was forgotten)
        self.last(f'mod={far}', *away)
        (new / 'carried-over.txt').unlink()
        self.pick()
        self.assertEqual(self.last(), [f'mod={new}', *away, f'mod10={far}'])

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_the_old_version_whose_drive_is_off_is_told_of(self):
        """It was chosen, or an earlier release's line has it: the new one started empty, with no word. Told once; and once it is there, asked about."""
        for chosen in (True, False):
            drive = self.root / 'drive'
            old = self.version('2.21.7', 'drive', 'deep', 'mine', files=MINE)
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            self.pick()                                                  # (the program's tools put beside it)
            shutil.rmtree(own)
            self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            (self.program / 'dsun.ini').write_text(f'mod={old}\n' + 'oldmod=3.0.0\n' * chosen)
            os.rename(drive, self.root / 'off')
            log = self.in_a_window(own, [('[picker] up', ['Return']), ("isn't there: ", ['Left', 'Return'])])
            self.assertEqual((self.started(own), self.here(own)), ([True], {}))
            self.assertNotIn("isn't there: ", self.pick())
            self.assertEqual(self.started(own), [True])
            os.rename(self.root / 'off', drive)
            self.assertIn(f'is in {old}', self.pick())
            self.assertEqual((self.started(own, old), self.here(own)), ([True, False], MINE), log)
            self.assertNotIn(' is in ', self.pick())
            shutil.rmtree(drive)                                         # (deleted once all is copied: nothing to tell)
            self.assertNotIn("isn't there: ", self.pick())
            shutil.rmtree(own)

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_the_program_s_own_folder_gone_is_told_of(self):
        """It was played last, and moved away: an older one beside the program started with no word (#447)."""
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', files={'Journal/journal.jsonl': 'months'}, source=True)
        self.pick()                                                      # (the program's tools put beside it, too)
        old = self.version('2.21.7', ZIP + '2.21.7', files={'Named saves/a.sav': 'old'})
        self.assertEqual((self.started(own, old), self.last()), ([True, False], ['mod=own']))
        os.rename(own, self.root / 'elsewhere')
        self.assertIn(f"isn't there: {own}", self.pick())                # (no window to say it in: said again at the next start)
        self.assertEqual((self.started(old), self.last()), ([True], ['mod=own']))
        log = self.in_a_window(old, [('[picker] up', ['Return']), ("isn't there: ", ['Left', 'Return'])])
        self.assertEqual((self.started(old), self.last()), ([True], [f'mod={old}']), log)
        self.assertNotIn("isn't there: ", self.pick())
        self.assertEqual(self.started(old), [True])
        os.rename(self.root / 'elsewhere', own)
        self.assertIn(f'is in {old}', self.pick())
        self.assertEqual((self.started(own, old), (own / 'Journal/journal.jsonl').read_text()), ([True, False], 'months'))

    @unittest.skipUnless(shutil.which('Xvfb') and shutil.which('xdotool'), 'needs Xvfb and xdotool')
    def test_another_old_version_chosen_while_the_last_one_is_away(self):
        """The message said that it is asked about once it is back, and it never was (10R2)."""
        far = self.version('2.21.5', 'drive', 'deep', 'mine', files={'Named saves/months.sav': 'months'})
        other = self.version('2.21.7', ZIP + '2.21.7', files=MINE)
        own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        self.last(f'mod={far}', 'oldmod=3.0.0')
        os.rename(self.root / 'drive', self.root / 'off')
        self.in_a_window(other, [('[picker] up', ['Return']), ("isn't there: ", ['Left', 'Return']), (f'is in {other}', ['Left', 'Left', 'Return'])])
        self.assertEqual((self.started(own, other), self.last()), ([False, True], [f'mod={other}', f'oldmod=3.0.0 {far}', f'mod2={far}']))
        for way in self.ways():                                          # (still away: nothing to ask)
            self.assertNotIn(' is in ', self.pick(*way))
            self.assertEqual(self.started(own, other), [False, True])
        os.rename(self.root / 'off', self.root / 'drive')
        log = self.pick()
        self.assertTrue(f'is in {far}' in log and f'is in {other}' in log, log)
        self.last(f'mod={other}', 'oldmod=3.0.0', f'mod2={far}')         # (chosen again, with that one there)
        self.assertNotIn(' is in ', self.pick())
        self.assertEqual(self.started(own, other), [True, True])

    def test_the_games_folder_moved(self):
        """The message said that the files aren't there, and the next one had them (10R3)."""
        old, own = self.versions()
        for at, said in ((f'/gone/{ZIP}2.21.7', True), ('/gone/another', False)):
            self.last(f'mod={at}', 'oldmod=3.0.0')
            log = self.pick()
            self.assertEqual((f"isn't there: {at}\n" in log, 'a folder of the same name in another place' in log, f'* The folder found is {old}.' in log),
                             (True, said, said), log)
            shutil.rmtree(own)
            self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
        self.last(f'mod=/gone/{ZIP}2.21.7', f'mod2={old}')               # (known where it is: another one)
        self.assertNotIn('a folder of the same name', self.pick())
        newer = self.version('3.1.0', ZIP + '3.1.0')
        self.last(f'mod=/gone/{ZIP}3.1.0')
        log = self.pick()
        self.assertTrue('it starts with your files.\n' in log and f'* The folder found is {newer}.' in log, log)

    def test_the_question_says_what_the_new_one_keeps(self):
        """Opened once, it has options of its own, and the old ones went beside them with no word (10R1). So did the Journal of a time back
        in the old one (11R2)."""
        old, own = self.versions(files={'settings.json': 'months', 'Journal/journal.jsonl': 'a'})
        self.assertNotIn('has options already', self.pick())
        (own / 'carried-over.txt').unlink()
        shutil.rmtree(own / 'Journal')
        (old / 'area-recovery-1-2.json').write_text('{}')                # (a map its editor was cut off with: it is to be saved in that folder)
        (own / 'settings.json').write_text('{}')
        log = self.pick()
        self.assertIn('3.0.0 has options already', log)
        self.assertNotIn("New entries in", log)
        self.assertIn("A map of yours in 2.21.7 isn't saved yet", log)
        self.assertEqual(list(own.glob('area-recovery*')), [])
        (old / 'area-recovery-1-2.json').unlink()
        self.assertEqual((own / 'Older version - settings.json').read_text(), 'months')
        (own / 'Journal/journal.jsonl').write_text('a, and b')
        (old / 'Journal/journal.jsonl').write_text('a, and c')
        self.last(f'mod={old}')                                          # (played again since)
        log = self.pick()
        self.assertIn("New entries in 2.21.7's Journal won't show in 3.0.0", log)
        self.assertNotIn("isn't saved yet", log)
        self.assertEqual({at.read_text() for at in (own / 'Journal').iterdir()}, {'a, and b', 'a, and c'})
        self.assertEqual((own / 'carried-over.txt').read_text().count('\n'), 1)

    def test_a_newer_one_under_any_name_is_asked_about(self):
        """Under its zip's name it was, and under one of the player's own it was passed over with no word (#448)."""
        for at in (('My Mod',), ('darksun-recompiled', 'My Mod'), ('My Mod', 'My Mod')):
            for way in self.ways():
                own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', files={'Journal/journal.jsonl': 'months'}, source=True)
                self.pick(*way)
                self.assertEqual(self.started(own), [True])
                new = self.version('3.1.0', *at)
                self.last('mod=own', 'oldmod=3.1.0')     # (chosen over it once)
                self.assertNotIn(' is in ', self.pick(*way))
                self.assertEqual(self.started(own, new), [True, False])
                self.last('mod=own')
                self.assertIn(f'the Obsidian Edition 3.1.0 is to start; 3.0.0 is in {own}', self.pick(*way))
                self.assertEqual((self.started(own, new), (new / 'Journal/journal.jsonl').read_text()), ([False, True], 'months'), (at, way))
                (self.program / 'dsun.ini').unlink()
                shutil.rmtree(own), shutil.rmtree(self.root / at[0] if at[0] == 'My Mod' else new)

    def test_the_mod_of_a_newer_release_of_the_program_is_not_taken(self):
        """It is made for that release, not for this one."""
        for at in (('0.4.0', 'darksun-recompiled'), ('darksun-recompiled 0.4.0',)):
            own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
            newer = self.version('3.1.0', *at, 'obsidian-edition', files=MINE, source=True)
            for way in self.ways():
                self.pick(*way)
                self.assertEqual(self.started(own, newer), [True, False], (at, way))
            shutil.rmtree(own), shutil.rmtree(self.root / at[0])

    @unittest.skipIf(os.name == 'nt' or sys.platform == 'darwin', 'a drive that takes both spellings for one')
    def test_folders_in_other_letters_are_the_player_s_too(self):
        """"named saves" alone, in a second folder of the same version, was passed over with no word (#449)."""
        for folder, empty in (('named saves', False), ('NAMED SAVES (wake of the ravager)', False), ('journal', False), ('named saves', True)):
            for source in (False, True):
                own = self.version('3.0.0', 'darksun-recompiled', 'obsidian-edition', source=True)
                self.pick()
                self.assertEqual(self.started(own), [True])
                name = 'journal.jsonl' if folder == 'journal' else 'a.SAV'
                second = self.version('3.0.0', ZIP + '3.0.0', files={f'{folder}/{name}': 'mine'}, source=source)
                if empty:
                    (second / 'Named saves').mkdir()
                log = self.pick()
                self.assertIn(f'is in {second}', log, (folder, source))
                self.assertEqual(self.started(own, second), [True, False])
                self.assertEqual([p.read_text() for p in own.rglob(name)], ['mine'], (folder, log))
                self.assertNotIn(' is in ', self.pick())
                (self.program / 'dsun.ini').unlink()
                shutil.rmtree(own), shutil.rmtree(second)

    def test_the_mod_that_came_with_the_program_is_last(self):
        self.mod('darksun-recompiled', 'obsidian-edition')
        own = self.mod(ZIP + '3.0.0')
        self.assertEqual(self.found('ds1o'), own)


if __name__ == '__main__':
    unittest.main()
