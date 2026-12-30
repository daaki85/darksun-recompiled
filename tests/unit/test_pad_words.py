#!/usr/bin/env python3
"""What the player is told of a controller's buttons is what runtime/pad.c sends: docs/PLAYING.md's "With a
controller", and the mod's Keys page (dsloader/keysscreen.py, CONTROLLER) when DS_MOD names the mod.

tests/pad_table.c prints what each button sends; WORDS has what both must then say of it. Change a button in pad.c
and this fails until the manual and the mod's page tell of it.

    DS_MOD=<mod>/obsidian-edition python3 tests/unit/test_pad_words.py
"""
import ast
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
KEYS_PAGE = Path(os.environ.get('DS_MOD', '')) / 'dsloader' / 'keysscreen.py'

# What is said of a key, a click or a wheel turn, by what it does in the game (the mod's HOW-THE-GAME-WORKS.md).
WORDS = {
    'click1': 'click', 'click3': 'right click', 'wheel-1': 'zoom out', 'wheel+1': 'zoom .*in',
    'Escape': 'escape|clos|game menu', 'I': 'inventory', 'M': 'area map', '1': 'leader', '2': 'leader', '4': 'leader',
    'Tab': 'enemy', 'Shift+Tab': 'enemy', 'Y': r'\byes\b', 'N': r'\bno\b', 'T': 'take all|loot', 'S': 'sell plain gear',
    'F5': 'quick save', 'F2': 'load', 'C': 'spell', 'U': r'\buse\b', 'V': 'character', 'L': 'combat log', 'G': 'guard',
    'W': 'wait', 'F10': 'take .*back', 'Q': r'\bend\b', 'F12': 'frames? a second|fps', 'Return': 'enter|attack', 'Space': 'space|computer control',
}
BUTTONS = {
    'A': 'a', 'B': 'b', 'X': 'x', 'Y': 'y', 'LB': 'leftshoulder', 'RB': 'rightshoulder', 'Start': 'start', 'Back': 'back',
    'LS': 'leftstick', 'RS': 'rightstick', 'Up': 'dpup', 'Right': 'dpright', 'Left': 'dpleft', 'Down': 'dpdown',
}
# Not in the table of what is sent (the sticks, the left trigger, the D-pad as it walks): tests/pad.c plays them.
MOVED = {'L stick', 'R stick', 'D-pad', 'LT'}
# The manual's names where they aren't those.
MANUAL = {'Left stick pressed': 'LS', 'Right stick pressed': 'RS', 'left stick pressed': 'LS',
          'D-pad up': 'Up', 'D-pad right': 'Right', 'D-pad left': 'Left', 'D-pad down': 'Down',
          'Left stick': 'L stick', 'Right stick': 'R stick', 'LT held': 'LT'}
# The mod's sections: where, and whether the right trigger is held.
SECTIONS = {'ON THE MAP': ('map', 0), 'HOLD RT AND PRESS': ('map', 1), 'IN A FIGHT': ('fight', 0),
            'HOLD RT IN A FIGHT': ('fight', 1), 'IN A WINDOW': ('window', 0), 'ON THESE PAGES': ('page', 0)}
# (Space, which does nothing out of a fight; U, which opens the screen that Up's C does)
UNTOLD = {('map', 1, 'Back'), ('map', 1, 'Right')}


def sent():
    """{(where, right trigger): {button: what it sends}}, by BUTTONS' names."""
    with tempfile.TemporaryDirectory() as folder:
        program = str(Path(folder) / 'pad_table')
        flags = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2'], text=True).split()
        subprocess.run(['cc', '-w', f'-I{ROOT / "runtime"}', '-o', program, str(ROOT / 'tests' / 'pad_table.c'), *flags, '-lm'],
                       check=True)
        lines = subprocess.check_output([program], text=True).splitlines()
    names, out = {v: k for k, v in BUTTONS.items()}, {}
    for line in lines:
        where, held, button, what = line.split(' ', 3)
        if button in names:
            out.setdefault((where, int(held)), {})[names[button]] = None if what == '-' else what
    return out


def manual():
    """{(where, right trigger): [(buttons, words)]} from the two tables of docs/PLAYING.md."""
    text = (ROOT / 'docs' / 'PLAYING.md').read_text(encoding='utf-8')
    text = text[text.index('### With a controller'):]
    text = text[:text.index('\n## ')]
    tables = [[[cell.strip() for cell in line.strip('|').split('|')] for line in table.splitlines()[2:]]
              for table in re.findall(r'(?:^\|.*\n)+', text, re.M)]
    assert len(tables) == 2, 'the two tables of "With a controller"'
    out = {}
    for held, (rows, places) in enumerate(zip(tables, (('map', 'fight', 'window'), ('map', 'fight')))):
        for buttons, *cells in rows:
            assert buttons.startswith('RT + ') == bool(held), buttons
            buttons = buttons.removeprefix('RT + ')
            for i, where in enumerate(places):
                if cells[i] != '-':    # (nothing the player needs there)
                    out.setdefault((where, held), []).append((MANUAL.get(buttons, buttons), cells[i]))
    return out


def page():
    """The same from the mod's Keys page."""
    names = {}
    for node in ast.parse(KEYS_PAGE.read_text(encoding='utf-8')).body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], 'id', '') in ('PRESSED', 'SAVE', 'FRAMES', 'CONTROLLER'):
            code = compile(ast.Expression(node.value), str(KEYS_PAGE), 'eval')
            names[node.targets[0].id] = eval(code, {'__builtins__': {}}, names)    # (tuples of words, and those three names)
    return {SECTIONS[heading]: list(lines) for sheet in names['CONTROLLER'] for column in sheet for heading, lines in column}


@unittest.skipUnless(shutil.which('cc') and shutil.which('pkg-config')
                     and not subprocess.run(['pkg-config', '--exists', 'sdl2']).returncode, 'needs a C compiler and SDL2')
class PadWords(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sent = sent()

    def told(self, tables):
        """Each line's words are what its buttons send, and the map's and the fight's buttons are all there."""
        for (where, held), lines in tables.items():
            does, there, others = self.sent[where, held], set(), False
            for buttons, words in lines:
                if words == 'as on the map':
                    others = True    # (looked at below: they do send the same)
                    continue
                for button in buttons.split(', '):
                    there.add(button)
                    if button in MOVED:
                        continue
                    with self.subTest(where=where, held=held, button=button, words=words):
                        self.assertIsNotNone(does[button], 'it sends nothing')
                        self.assertRegex(words.lower(), WORDS[does[button]])
            if where not in ('map', 'fight'):
                continue
            for button, what in does.items():
                same = held and what == self.sent[where, 0][button]    # (the trigger changes nothing there)
                if what and not same and button not in there and (where, held, button) not in UNTOLD:
                    with self.subTest(where=where, held=held, button=button):
                        self.assertTrue(others, 'not told of')
                        self.assertEqual(what, self.sent['map', held][button])

    def test_the_manual(self):
        tables = manual()
        self.assertEqual(set(tables), {('map', 0), ('fight', 0), ('window', 0), ('map', 1), ('fight', 1)})
        self.told(tables)

    @unittest.skipUnless(KEYS_PAGE.is_file() and '\nCONTROLLER = ' in KEYS_PAGE.read_text(encoding='utf-8'),
                         'needs DS_MOD, a mod whose Keys page has the controller')
    def test_the_mods_keys_page(self):
        tables = page()
        self.assertEqual(set(tables), set(SECTIONS.values()))
        self.told(tables)


if __name__ == '__main__':
    unittest.main()
