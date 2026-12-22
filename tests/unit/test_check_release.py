"""tools/check_release.py: the gate that keeps the games' code out of a public release. Every file of the zip
is read for a lifted routine's symbol, whatever its name says it is: an object file, a library or a debug
file holds the names of what was compiled into it, as a program does.

python3 -m unittest discover tests/unit"""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

import check_release  # noqa: E402

CLEAN = {'r/dsun.exe': b'MZ...DSUN_BUILTIN_GAMES=none\x00...', 'r/SDL2.dll': b'MZ...',
         'r/builder/gcc/mingw64/lib/gcc/libgcc.a': b'!<arch>\n__udivdi3\x00',
         'r/builder/tools/build_game.py': b"print('builds the player\\'s own game')\n",
         **check_release.a_mod()}


class EveryFileRead(unittest.TestCase):
    def test_clean(self):
        self.assertEqual(check_release.problems(check_release._zip(CLEAN)), [])

    def test_lifted_symbol_in_any_binary(self):
        for name in ('r/builder/obj/recomp_3.o', 'r/builder/obj/recomp_3.obj', 'r/builder/libgame.a',
                     'r/builder/game.lib', 'r/game.pdb', 'r/builder/game.dylib', 'r/builder/ds1'):
            found = check_release.problems(check_release._zip({**CLEAN, name: b'\x7fELF\x00ds1_fn_2E27E\x00'}))
            self.assertTrue(found and found[0].startswith(name), (name, found))

    def test_lifted_text_in_any_source(self):
        text = b'#include "recomp_all.h"\n\nvoid ds2o_fn_1A2B3(CPU *cpu)\n{\n'
        for name in ('r/notes/lifted.cpp', 'r/notes/lifted.inl', 'r/notes/lifted.c.orig'):
            found = check_release.problems(check_release._zip({**CLEAN, name: text}))
            self.assertTrue(found and found[0].startswith(name), (name, found))

    def test_every_file_of_the_games(self):
        # (the sequel's whole CD, game.gog, its speech and its music went through: only the programs and
        # seven kinds of data were known. The names are those of GOG's two folders)
        names = ['CHARTRAN.EXE', 'RESOURCE.GFF', '1.FLI', 'game.gog', 'game.ins', 'MUSIC/Track02.ogg', 'SPCH100.VOC', 'SOUND001.VOC',
                 'ITEMS.BIN', 'DJ.DAT', 'GM1.BNK', 'STDPATCH.AD', 'SVIEW.EXE', 'PATCH.EXE', 'PATCH.RTP', 'SOUND_DS.EXE',
                 'SOUND.CFG', 'SOUND.INI', 'SOUND.BAT', 'RAVAGER.BAT', 'DARKSUN.BAT', 'GRAVIS.EXE', 'MIDITSR.EXE',
                 'ULTRAMID.EXE', 'SSI1.INI', 'UM206A.INI', 'Cluebook.PDF', 'Manual.pdf', 'goggame-1432903719.info']
        for name in names:
            for spelt in (name, name.lower()):
                found = check_release.problems(check_release._zip({**CLEAN, f'r/game/{spelt}': b'x'}))
                self.assertEqual(found, [f"r/game/{spelt}: a game's file"])

    def test_the_game_folders_themselves(self):
        # GOG's own extras beside the game: a DOSBox, its installer's folders, a readme
        other = {'dosbox', '__redist', '__support', 'app', 'commonappdata', 'tmp'}
        for folder in (os.environ.get('DSUN_SL'), os.environ.get('DSUN_WOTR')):
            if not folder or not os.path.isdir(folder):
                continue
            for name in sorted(os.listdir(folder)):
                if name.lower() in other or name.lower() == 'readme.txt' or os.path.isdir(os.path.join(folder, name)):
                    continue
                self.assertTrue(check_release.GAME_FILES.search(name), f'{folder}/{name}')

    def test_self_test(self):
        check_release.self_test()


if __name__ == '__main__':
    unittest.main()
