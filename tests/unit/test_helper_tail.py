"""Check helper entry discovery using a small NASM image with no game files."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import entries_carry
import helper_symbols


@unittest.skipUnless(shutil.which('nasm'), 'needs NASM')
class HelperTail(unittest.TestCase):
    def test_why_a_helper_was_not_read(self):
        """The build's message has nasm's own error (issue 405), or that the source and the helper don't match."""
        with tempfile.TemporaryDirectory() as folder:
            source, built = Path(folder, 'helper.asm'), Path(folder, 'HELPER.EXE')
            self.assertIn('not beside', helper_symbols.why_not_read(source))
            source.write_text("db 'MZ'\ndw %no_such_function('A')\n")
            self.assertEqual((None, None), helper_symbols.assemble(source))
            self.assertRegex(helper_symbols.why_not_read(source), r'^nasm [0-9.]+\S* stopped: helper\.asm:2: ')
            source.write_text("db 'MZ'\n")
            built.write_bytes(b'MZ-')
            self.assertEqual('the source does not assemble to HELPER.EXE', helper_symbols.why_not_read(source, built))

    def test_named_tail_data_and_following_routine(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'helper.asm')
            for declaration in ("signature db 'TAIL'", 'slots times 8 db 0'):
                with self.subTest(declaration=declaration):
                    source.write_text(f"""bits 16
section mz start=0
db 'MZ'
times 6 db 0
dw 1
times 6 db 0
section image follows=mz vstart=0
entry:
    ret
times 15 db 0
image_end:
PARAS equ 1
section tail follows=image vstart=0
tail_start:
{declaration}
handler:
    ret
""")
                    labels = helper_symbols.symbols(source, needed=('entry', 'tail_start', 'handler'))
                    self.assertIsNotNone(labels)
                    self.assertEqual(helper_symbols.code_labels(source), [labels['entry'], labels['handler']])

    def test_the_way_back_of_seg_near(self):
        # (DSCLOG's tail runs a routine of the segment by RETF, and nothing calls the code it comes back to:
        # the druid's room of 2026-12-26 put six such sites in the tail, most reached by no convergence run)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'helper.asm')
            source.write_text("""bits 16
%macro seg_near 1
    push cs
    push word %%back
    push gs
    push word %1
    retf
%%back:
%endmacro
section mz start=0
db 'MZ'
times 6 db 0
dw 1
times 6 db 0
section image follows=mz vstart=0
entry_far:
    retf
times 15 db 0
section tail follows=image vstart=0
tail_start: db 'TAIL'
handler:
    nop
    seg_near entry_far
    ret
""")
            at = helper_symbols.symbols(source, needed=('entry_far', 'handler'))
            self.assertEqual(helper_symbols.code_labels(source), [at['entry_far'], at['handler'], at['handler'] + 11])

    def tail_labels(self, call, end='times 15 db 0', tail=''):
        """(code_labels, MADE_FAR's place) of a small helper whose segment ends with CALL, then END: MADE_FAR's label is a
        macro's own, so only a call site gives it away; TAIL's lines come first in the tail, after its mark."""
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'helper.asm')
            source.write_text(f"""bits 16
%macro made 1
%1: nop
    ret
%endmacro
section mz start=0
db 'MZ'
times 6 db 0
dw 1
times 6 db 0
section image follows=mz vstart=0
tail_call: ret
tail_site: ret
tail_go: ret
{call}
{end}
section tail follows=image vstart=0
tail_start: db 'TAIL'
{tail}
    made made_far
""")
            at = helper_symbols.symbols(source, needed=('made_far', 'tail_start'))
            return helper_symbols.code_labels(source), at['made_far']

    def test_the_tail_routines_the_segment_calls(self):
        # (both helpers' ways to a routine of the tail, whose label a macro may have made: DSCLOG2's SHAPE_ALL_FAR was
        # in no list, and a fight won in Wake as a beast stayed one, 2026-12-26)
        for call in ('push word made_far\n call tail_call', 'mov ax, made_far\n call tail_call',
                     'push word made_far\n jmp near tail_site', 'push word made_far\n jmp short tail_site',   # (#390)
                     'call tail_go\n dw made_far'):
            for end in ('ret\n times 15 db 0', ''):                                    # (the segment's last bytes: #391)
                with self.subTest(call, end=end):
                    labels, made = self.tail_labels(call, end)
                    self.assertEqual(labels, [made])

    def test_bytes_like_a_tail_call_in_a_table(self):
        # (#393: the bytes of `push word 2 / call tail_call`, a call of what is data, and a call with no word beside it)
        for call in ('db 0x68, 2, 0, 0xE8, 0xF7, 0xFF', 'push word tail_start\n call tail_call',
                     'push word made_far\n nop\n call tail_call'):
            with self.subTest(call):
                self.assertEqual(self.tail_labels(call)[0], [])

    def test_bytes_like_seg_near_in_a_table(self):
        # (#393: a SEG_NEAR site's bytes, their way back into the text after them)
        table = "table: db 0x0E, 0x68, 14, 0, 0x0F, 0xA8, 0x68, 0, 0, 0xCB, 'ABCD'"
        self.assertEqual(self.tail_labels('nop', tail=table)[0], [])

    def test_tables_a_macro_writes_are_no_code(self):
        # (#389: DSCLOG's AREA_NEW and seven more, whose first line is a macro's name)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'helper.asm')
            source.write_text("""bits 16
%macro row 2
    db %1
    dw %2
%endmacro
%macro go 1
    mov ax, %1
%endmacro
section mz start=0
db 'MZ'
times 6 db 0
dw 1
times 6 db 0
section image follows=mz vstart=0
table:
    row 0x90, 0xC3C3
rows:
    %rep 2
    row 1, 2
    %endrep
filled:
    times 4 db 0x90
routine:
    go 5
    ret
idle:
    times 3 nop
    ret
""")
            at = helper_symbols.symbols(source, needed=('routine', 'idle'))
            self.assertEqual(helper_symbols.code_labels(source), [at['routine'], at['idle']])

    def test_a_table_carried_as_code_is_left_out(self):
        # (DSCLOG2's site_table: its words, read as code, called into the zeros after the tail, and one
        # function of 3,292 instructions kept the compiler busy for over 20 minutes)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'dsclog2.asm')
            source.write_text("""bits 16
section mz start=0
db 'MZ'
times 6 db 0
dw 1
times 6 db 0
section image follows=mz vstart=0
entry:
    ret
table:                  ; (a word each)
    dw entry
mark db 'M'
handler:
    ret
section tailz follows=image vstart=0
buffer times 8 db 0         ; (DSCLOG2's ww_table, fx_table, way_text: issue 400)
""")
            subprocess.run(['nasm', '-f', 'bin', '-o', str(Path(folder, 'DSCLOG2.EXE')), str(source)], check=True)
            carry = Path(folder, 'carry.txt')
            carry.write_text(''.join(f'misses @{name}+0.0000\n' for name in ('table', 'mark', 'handler', 'buffer')))
            got, kept, lost = entries_carry.resolve([carry], folder, 'ds2o', {'tsr': {'load': 0xB010}, 'modules': []})
            self.assertEqual((got['misses'], kept, lost), (['B0104'], 1, 3))

    def test_an_address_in_a_module_goes_with_its_module(self):
        # (a helper 2.5 KB longer had the modules fitted another way: an entry carried past the helper's end by the
        # same amount as the others ran over the BIOS's stubs, and Wake of the Ravager ended as it started, 2026-12-25)
        def layout(*places):
            return {'tsr': {'load': 0xB010}, 'modules': [{'index': n, 'seg': seg, 'size': 0x100} for n, seg in enumerate(places)]}
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, 'dsclog2.asm')
            source.write_text("bits 16\nsection mz start=0\ndb 'MZ'\ntimes 6 db 0\ndw 1\ntimes 6 db 0\n"
                              "section image follows=mz vstart=0\nentry:\n    ret\n")
            subprocess.run(['nasm', '-f', 'bin', '-o', str(Path(folder, 'DSCLOG2.EXE')), str(source)], check=True)
            lists = Path(folder, 'ds2o-new')
            lists.mkdir()
            Path(lists, 'misses.txt').write_text('01234\nC8010\n90020\nB8000\n')
            self.assertEqual(entries_carry.save(str(lists), folder, layout(0xC800, 0x9000)), (3, 1))
            old = Path(folder, 'old.txt')
            old.write_text('# helper 00000000, loaded at B010h (tools/entries_carry.py)\nmisses @end+30h\nmisses 98008\nmisses 05678\n')
            got, _, lost = entries_carry.resolve([str(lists / 'carry.txt'), old], folder, 'ds2o', layout(0x9800, 0xD000))
            self.assertEqual((got['misses'], lost), (['01234', '98010', 'D0020', '05678'], 2))


if __name__ == '__main__':
    unittest.main()
