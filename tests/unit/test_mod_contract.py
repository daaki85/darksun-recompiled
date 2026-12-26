#!/usr/bin/env python3
"""What this program and the Obsidian Edition must agree on, read from both sources: no game, no build.

The program finds these by place or by name in what the mod's helper and Loader give it, and a wrong
one says nothing in play: the wide map's night or the names over the figures just stop showing.

- the helper's header (DSCLOG, DSCLOG2): each field's offset here against nasm's map of the helper;
- the helpers' signatures;
- the private files' shapes: DSS1 and DSI4 (the Loader's widesheet.py, runtime/wide_screens.c);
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
    (1901, 2138, 'night_off'), (None, 1992, 'ghost_tab'),
]
HEADER_START = 20    # below it: the signature and the words the helper's own start uses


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

    def test_every_header_offset_in_the_runtime_is_listed(self):
        listed = {offset for field in FIELDS for offset in field[:2] if offset is not None}
        used = set()
        for path in sorted(RUNTIME.glob('*.c')):
            if path.name == 'cd.c':    # (its hdr is the CD driver's request)
                continue
            text = path.read_text(encoding='utf-8')
            for args in re.findall(r'mem_read(?:8|16|32)\(\w+, ?hdr, ?([^)]*)\)', text):
                used.update(int(n) for n in re.findall(r'(?<![\w])\d+(?!\w)', args))
            used.update(int(n) for n in re.findall(r'(?:mem\[hdr|\(hdr & 15\)) \+ (\d+)', text))
        used = {n for n in used if n > HEADER_START} - {171, 271}    # (the rule words' high bytes)
        self.assertEqual(used - listed, set(), 'offsets read here with no field in FIELDS')
        self.assertEqual(listed - used, set(), 'fields in FIELDS that nothing here reads')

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

    def test_the_status_record(self):
        loader, text = constants(MOD / 'dsloader' / 'freeze.py'), source('bios.c')
        at, size, last = re.search(r'STATUS_AT = (\w+), STATUS_SIZE = (\w+), STATUS_LAST = (\w+)', text).groups()
        self.assertEqual((loader['RECOMPILED_STATUS'], loader['STATUS_SIZE'], loader['STATUS_LAST']),
                         (int(at, 0), int(size, 0), int(last, 0)))
        self.assertIn(f'"{loader["STATUS_SIG"].decode()}"', text)

    def test_every_variable_the_loader_sets_is_read_here(self):
        sets = set()
        for path in (MOD / 'dsloader').glob('*.py'):
            sets.update(re.findall(r'"(DS_[A-Z0-9_]+)"', path.read_text(encoding='utf-8')))
        self.assertGreater(len(sets), 10)
        here = ''.join(p.read_text(encoding='utf-8') for f in ('runtime', 'tools')
                       for p in (ROOT / f).rglob('*') if p.suffix in ('.c', '.h', '.py'))
        self.assertEqual({name for name in sets if f'"{name}"' not in here and f"'{name}'" not in here}, set())


if __name__ == '__main__':
    unittest.main()
