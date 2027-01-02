#!/usr/bin/env python3
"""What this program and the Obsidian Edition must agree on, read from both sources: no game, no build.

The program finds these by place or by name in what the mod's helper and Loader give it, and a wrong
one says nothing in play: the wide map's night or the names over the figures just stop showing.

- the helper's header (DSCLOG, DSCLOG2): each field's offset here against nasm's map of the helper;
- the helpers' signatures;
- the private files' shapes: DSS1 and DSI4 (the Loader's widesheet.py, runtime/wide_screens.c), DSC1
  (creationinfo.py, wide_creation.c), PAG1 and TYR1 (pagescreen.py, calendarscreen.py, calendar.c);
- the night's and the lights' tables in the helpers' tail (light_world in runtime/wide.c);
- the status record (runtime/bios.c, the Loader's freeze.py);
- the environment variables the Loader sets.

    DS_MOD=<mod>/obsidian-edition python3 tests/unit/test_mod_contract.py
"""
import ast
import os
import re
import shutil
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import helper_symbols  # noqa: E402

MOD = Path(os.environ.get('DS_MOD', ''))
RUNTIME = ROOT / 'runtime'
SIZES = {'char': 1, 'uint8_t': 1, 'int8_t': 1, 'uint16_t': 2, 'int16_t': 2, 'uint32_t': 4}

# The header's fields the runtime reads or writes: (offset in DSCLOG, in DSCLOG2; None: not used), the
# label in the mod's assembler source.
FIELDS = [
    (142, 142, 'far_seg'), (150, 150, 'look_seq'), (152, 152, 'look_reply'), (154, 154, 'look_who'),
    (156, 156, 'look_off'), (158, 158, 'look_full_off'), (160, 160, 'look_on'), (170, 170, 'rules'),
    (172, 172, 'board_psi'), (173, 173, 'board_disc'), (174, 174, 'board_off'), (204, 204, 'stealth'),
    (270, 270, 'rules_hi'), (1826, None, 'ghost_seg'), (1834, 1834, 'tail_seg'), (1838, 1838, 'lbl_off'),
    (1901, 2138, 'night_off'), (None, 1992, 'ghost_tab'), (1890, 1924, 'squares_on'), (208, 2032, 'sq_aoo_off'),
]
HEADER_START = 20    # up to it: the signature and the words the helper's own start uses

# Every read and write of those fields in the runtime, as it is written there (spaces aside), so that each offset is
# held to what its value is used as: {sl_...} is the field's offset in DSCLOG, {rav_...} in DSCLOG2. A field at one
# offset in both is read with one number.
READS = {
    'main.c': ('cpu->mem[hdr + {sl_rules}] = r & 0xFF; cpu->mem[hdr + 171] = (r >> 8) & 0xFF;',
               'cpu->mem[hdr + {sl_rules_hi}] = (r >> 16) & 0xFF; cpu->mem[hdr + 271] = (r >> 24) & 0xFF;'),
    'fight_text.c': ('enum { HDR_TAIL = {sl_tail_seg}, HDR_SLOTS = {sl_lbl_off} };',
                     'tail = mem_read16(cpu, hdr, HDR_TAIL); base = tail*16u + mem_read16(cpu, hdr, HDR_SLOTS);'),
    'wide.c': ('key = mem_read16(cpu, hdr, {sl_stealth}) + 1;',
               'seg = mem_read16(cpu, hdr, ravager ? {rav_far_seg} : {sl_ghost_seg}), '
               'tab = ravager ? mem_read16(cpu, hdr, {rav_ghost_tab}) : 0x2100;',
               'at = mem_read16(cpu, hdr, {sl_tail_seg})*16u + '
               'mem_read16(cpu, hdr, ravager ? {rav_night_off} : {sl_night_off});',
               'if (mem_read16(cpu, hdr, ravager ? {rav_squares_on} : {sl_squares_on})) {',
               'off = mem_read16(cpu, hdr, ravager ? {rav_sq_aoo_off} : {sl_sq_aoo_off}), blow = '),
    'wide_creation.c': ('cpu->mem[hdr + {sl_board_psi}] = 1;', 'cpu->mem[hdr + {sl_board_psi}] = 0;',
                        'cpu->mem[hdr + {sl_board_disc}] = board_psion ? 0xFF : (uint8_t)(board_disc - 1);',
                        'off = mem_read16(cpu, hdr >> 4, (hdr & 15) + {sl_board_off});',
                        'call_game(cpu, hdr >> 4, mem_read16(cpu, hdr >> 4, (hdr & 15) + {sl_board_off}) + (hdr & 15), member);'),
    'wide_screens.c': ('!mem_read16(cpu,hdr,{sl_look_on})) return;',
                       'if (mem_read16(cpu,hdr,{sl_look_who})!=who || '
                       'mem_read16(cpu,hdr,{sl_look_seq})!=mem_read16(cpu,hdr,{sl_look_reply})) return;',
                       'tail=mem_read16(cpu,hdr,{sl_tail_seg}), full=mem_read16(cpu,hdr,{sl_look_full_off});',
                       'short_off=mem_read16(cpu,hdr,{sl_look_off});'),
}


def source(name):
    return (RUNTIME / name).read_text(encoding='utf-8')


def struct_size(text, name):
    """The bytes of the C struct NAME, whose fields are arrays or single values with no padding."""
    body = re.search(r'typedef struct \{([^}]*)\}\s*' + name + ';', text).group(1)
    size = 0
    for kind, fields in re.findall(r'(\w+)\s+([^;]+);', body):
        for field in fields.split(','):
            count = 1
            for n in re.findall(r'\[(\d+)\]', field):
                count *= int(n)
            size += SIZES[kind] * count
    return size


def constants(path):
    """The module's plain constants, by name, without importing it."""
    out = {}
    for node in ast.parse(path.read_text(encoding='utf-8')).body:
        if not isinstance(node, ast.Assign):
            continue
        target = node.targets[0]
        try:
            value = ast.literal_eval(node.value)
        except ValueError:
            continue
        if isinstance(target, ast.Tuple):
            out.update(zip((t.id for t in target.elts), value))
        elif isinstance(target, ast.Name):
            out[target.id] = value
    return out


@unittest.skipUnless((MOD / 'dsloader' / 'widesheet.py').is_file(), 'needs DS_MOD, the mod\'s obsidian-edition folder')
class ModContract(unittest.TestCase):
    @unittest.skipUnless(shutil.which('nasm'), 'needs NASM')
    def test_the_helper_header_has_each_field_where_the_runtime_reads_it(self):
        for column, name in enumerate(('DSCLOG', 'DSCLOG2')):
            wanted = {field[2]: field[column] for field in FIELDS if field[column] is not None}
            found = helper_symbols.symbols(MOD / 'dos' / f'{name.lower()}.asm', MOD / 'dos' / f'{name}.EXE',
                                           needed=(), extra=wanted)
            self.assertIsNotNone(found, f'{name}: the source does not assemble to the EXE beside it')
            for label, offset in wanted.items():
                with self.subTest(helper=name, field=label):
                    self.assertEqual(found.get(label), offset)

    def test_each_read_of_the_header_is_of_the_field_it_is_used_as(self):
        """READS with FIELDS' offsets in them, found in the runtime as written, and no other read of the header left:
        two fields, or the two games' offsets of one, can't change places unseen (Codex, #404)."""
        offsets = {f'{game}_{label}': at for one, two, label in FIELDS for game, at in (('sl', one), ('rav', two))}
        names = set(re.findall(r'\{(\w+)\}', ''.join(''.join(reads) for reads in READS.values())))
        self.assertEqual({n.split('_', 1)[1] for n in names}, {label for _, _, label in FIELDS})
        for path in sorted(RUNTIME.glob('*.c')):
            if path.name == 'cd.c':    # (its hdr is the CD driver's request)
                continue
            text = re.sub(r'\s+', '', path.read_text(encoding='utf-8'))
            for read in READS.get(path.name, ()):
                wanted = re.sub(r'\s+', '', re.sub(r'\{(\w+)\}', lambda m: str(offsets[m.group(1)]), read))
                with self.subTest(file=path.name, read=read):
                    self.assertIn(wanted, text)
                text = text.replace(wanted, '')
            left = [found for found in re.findall(r'mem_read(?:8|16|32)\(\w+,hdr,[^;]*?\)|mem\[hdr\+\d+\]|\(hdr&15\)\)?\+\d+', text)
                    if any(int(n) > HEADER_START for n in re.findall(r'(?<!\w)\d+(?!\w)', found.replace('hdr&15', '')))]
            self.assertEqual(left, [], f'{path.name}: a read of the header that READS has not')

    def test_the_helpers_signatures(self):
        for name, signature in (('DSCLOG', b'DSCLOGvf'), ('DSCLOG2', b'DSCLOGR1')):
            data = (MOD / 'dos' / f'{name}.EXE').read_bytes()
            start = struct.unpack_from('<H', data, 8)[0] * 16
            self.assertEqual(data[start:start + 8], signature, name)
            for file in ('wide.c', 'wide_screens.c'):
                self.assertIn(f'"{signature.decode()}"', source(file), f'{file}: {name}')

    def test_the_party_and_item_files(self):
        text, loader = source('wide_screens.c'), MOD / 'dsloader' / 'widesheet.py'
        names, written = constants(loader), loader.read_text(encoding='utf-8')
        self.assertEqual(struct.calcsize(names['ITEM_ROW']), struct_size(text, 'ItemRow'))
        packed = re.findall(r'struct\.pack\("(<[^"]+)"', written)
        self.assertIn(struct_size(text, 'PartyText'), [struct.calcsize(f) for f in packed])
        self.assertIn(struct_size(text, 'BornText'), [struct.calcsize(f) for f in packed])
        self.assertIn('b"DSS1"', written)
        self.assertIn('"DSS1"', text)
        version = int(re.search(r'b"DSI(\d)"', written).group(1))
        self.assertIn(f"header[3]<='{version}'", text)

    def test_the_creation_index(self):
        loader, text = MOD / 'dsloader' / 'creationinfo.py', source('wide_creation.c')
        self.assertIn('lines = ["DSC1"]', loader.read_text(encoding='utf-8'))
        self.assertIn(r'"DSC1\n"', text)
        for field in constants(loader)['FIELDS']:
            with self.subTest(field=field):
                self.assertIn(f'strcmp(p, "{field}")', text)

    def test_the_pages_over_the_game(self):
        path, text = MOD / 'dsloader' / 'pagescreen.py', source('calendar.c')
        written, names = path.read_text(encoding='utf-8'), constants(path)
        older = (MOD / 'dsloader' / 'calendarscreen.py').read_text(encoding='utf-8')
        for mark, loader in (('PAG1', written), ('TYR1', older)):
            self.assertIn(f'b"{mark}"', loader)
            self.assertIn(f'"{mark}"', text)
        self.assertIn('struct.pack("<5HB", *b[:5], KEYS.index(b.key))', written)    # (left, top, right, bottom, target; key)
        self.assertRegex(text, r'read_rect\(f, b\);\s+b->target = SDL_ReadLE16\(f\);\s+b->key = SDL_ReadU8\(f\);')
        self.assertIn('struct.pack("<4H", *r)', older)
        keys = [k.strip() for k in re.search(r'enum \{ (KEY_NONE[^}]*), KEYS \}', text).group(1).split(',')]
        self.assertEqual(['KEY_' + (k or 'None').upper() for k in names['KEYS']], keys)
        close, ask = re.search(r'CLOSE = (\w+), ASK = (\w+)', text).groups()
        self.assertEqual((names['CLOSE'], names['ASK']), (int(close, 0), int(ask, 0)))
        most = {int(n) for n in re.search(r'MAX_PAGES = (\d+), MAX_BUTTONS = (\d+)', text).groups()}
        self.assertEqual(most, {int(re.search(r'MOST_PAGES = MOST_BUTTONS = (\d+)', written).group(1))})

    @unittest.skipUnless(shutil.which('nasm'), 'needs NASM')
    def test_the_night_and_light_tables(self):
        # (light_world: NIGHT_ON, then the hour's 256 colours and five light tables, the party's four lights,
        # WLD1 and WORLD_ON, 640 bytes of profiles, 30 of sizes, DARK and its radii, COOL)
        night_to_world, world_to_dark = 1 + 1536 + 4, 5 + 640 + 30
        for name in ('DSCLOG', 'DSCLOG2'):
            with self.subTest(helper=name):
                exe = MOD / 'dos' / f'{name}.EXE'
                found = helper_symbols.symbols(MOD / 'dos' / f'{name.lower()}.asm', exe, needed=(),
                                               extra=('night_on', 'night_tab', 'world_mark'))
                self.assertEqual(found['night_tab'] - found['night_on'], 1)
                self.assertEqual(found['world_mark'] - found['night_on'], night_to_world)
                data = exe.read_bytes()
                image = data[struct.unpack_from('<H', data, 8)[0] * 16:]
                night, dark = found['night_on'], found['world_mark'] + world_to_dark
                self.assertEqual((image[night - 10:night], image[dark:dark + 4], image[dark + 7:dark + 11]),
                                 (b'LIGHTNIGHT', b'DARK', b'COOL'))

    def test_the_marks_on_a_lights_kind(self):
        text = (MOD / 'dos' / 'light_sizes.inc').read_text(encoding='utf-8')
        self.assertEqual(int(re.search(r'LIGHT_MARKS = (\w+)', source('wide.c')).group(1), 0),
                         int(re.search(r'^LIT_BITS\s+equ (\w+)', text, re.M).group(1), 0))

    def test_the_status_record(self):
        loader, text = constants(MOD / 'dsloader' / 'freeze.py'), source('bios.c')
        at, size, last = re.search(r'STATUS_AT = (\w+), STATUS_SIZE = (\w+), STATUS_LAST = (\w+)', text).groups()
        self.assertEqual((loader['RECOMPILED_STATUS'], loader['STATUS_SIZE'], loader['STATUS_LAST']),
                         (int(at, 0), int(size, 0), int(last, 0)))
        self.assertIn(f'"{loader["STATUS_SIG"].decode()}"', text)

    def test_the_pointers_place(self):
        """The word saying what the game's pointer is in the wide picture (wide_view.h, combatlog.py)."""
        loader, text = constants(MOD / 'dsloader' / 'combatlog.py'), source('wide_view.h')
        at, off_log, stands_in = re.search(
            r'POINTER_PLACE = (\w+), POINT_OFF_LOG = (\w+), POINT_STANDS_IN = (\w+)', text).groups()
        self.assertEqual((loader['POINTER_PLACE'], loader['OFF_LOG'], loader['STANDS_IN']),
                         (0x400 + int(at, 0), int(off_log, 0), int(stands_in, 0)))

    def test_the_question_for_a_newer_version_is_the_same_in_both(self):
        self.assertEqual((MOD / 'dsloader/releasecheck.py').read_bytes(), (ROOT / 'tools/release_check.py').read_bytes())

    def test_every_variable_the_loader_sets_is_read_here(self):
        sets = set()
        for path in (MOD / 'dsloader').glob('*.py'):
            sets.update(re.findall(r'"(DS_[A-Z0-9_]+)"', path.read_text(encoding='utf-8')))
        self.assertGreater(len(sets), 10)
        here = ''.join(p.read_text(encoding='utf-8') for f in ('runtime', 'tools')
                       for p in (ROOT / f).rglob('*') if p.suffix in ('.c', '.h', '.py'))
        self.assertEqual({name for name in sets if f'"{name}"' not in here and f"'{name}'" not in here}, set())


@unittest.skipUnless((MOD / 'dsloader' / 'widesheet.py').is_file(), 'needs DS_MOD, the mod\'s obsidian-edition folder')
class LoaderBusy(unittest.TestCase):
    """loader_said_busy tells the Loader's refusals, where a game runs already, from a Loader that broke (the mod's issue 2068)."""

    def test_refusals(self):
        body = (RUNTIME / 'loader_start.c').read_text().split('static int loader_said_busy', 1)[1].split('\n}\n', 1)[0]
        phrases = re.findall(r'strstr\(buf, "([^"]+)"\)', body)
        sys.path.insert(0, str(MOD))
        try:
            from dsloader import launch
        finally:
            sys.path.remove(str(MOD))
        folder = (MOD / 'dsloader' / 'folderlock.py').read_text(encoding='utf-8')
        for said in (launch.busy_line(5, "The Loader's window"), launch.busy_line(0, ''), launch.game_running_line(5),
                     folder.split('def _busy(', 1)[1].split('\ndef ', 1)[0], folder.split('def _running(', 1)[1].split('\ndef ', 1)[0]):
            self.assertTrue(any(p in said for p in phrases), said[:120])
        broke = "Traceback (most recent call last):\nModuleNotFoundError: No module named 'tkinter'"
        self.assertFalse(any(p in broke for p in phrases))


if __name__ == '__main__':
    unittest.main()
