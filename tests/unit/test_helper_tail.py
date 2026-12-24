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
""")
            self.assertEqual(helper_symbols.data_labels(source), {'table', 'mark'})
            subprocess.run(['nasm', '-f', 'bin', '-o', str(Path(folder, 'DSCLOG2.EXE')), str(source)], check=True)
            carry = Path(folder, 'carry.txt')
            carry.write_text(''.join(f'misses @{name}+0.0000\n' for name in ('table', 'mark', 'handler')))
            got, kept, lost = entries_carry.resolve([carry], folder, 'ds2o', 0xB010)
            self.assertEqual((got['misses'], kept, lost), (['B0104'], 1, 2))


if __name__ == '__main__':
    unittest.main()
