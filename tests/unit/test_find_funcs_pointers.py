"""The finder follows two ways to a routine that no call names (no game files: the bytes are made here).

- A near table of routines indexed by DI under a mask (`and di, 7 / ... / call [di+table]`): the text
  printer's four ways to set a line, reached by "%P".
- A routine handed on as a far pointer of the code's own segment (`mov ax, imm / push cs / push ax`): what
  the sample driver calls when a part has ended.

Both games have both; neither was in the finder's list (found by ElWardoLoco's Preserver Decomp, 2026-12-24)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from dsimage import Decoder        # noqa: E402
from find_funcs import Finder      # noqa: E402

CS = 0x1000
START = 0x0100
TABLE = 0x0400
ARMS = [0x0200, 0x0210, 0x0220, 0x0230]
BEYOND = 0x0240                                        # (the word after the table's four)


class FakeImage:
    def __init__(self, code):
        mem = bytearray(0x20000)
        base = CS * 16
        mem[base + START:base + START + len(code)] = code
        for a in ARMS + [BEYOND]:
            mem[base + a] = 0xC3                       # ret
        for k, a in enumerate(ARMS + [BEYOND]):
            mem[base + TABLE + 2 * k:base + TABLE + 2 * k + 2] = a.to_bytes(2, 'little')
        self.mem = bytes(mem)
        self.int_originals = {}
        self.segs = []
        self.stub_target = {}
        self._dec = Decoder(self.mem[base:base + 0x10000], base_offset=base)

    def seg_of(self, lin):
        return CS

    def decode_at(self, cs, ip):
        self._dec.pos = ip
        try:
            return self._dec.decode_one()
        except (IndexError, KeyError):
            return None

    def u16(self, lin):
        return self.mem[lin] | (self.mem[lin + 1] << 8)


def calls(code):
    f = Finder(FakeImage(bytes.fromhex(code)))
    f.entries[CS * 16 + START] = CS
    return sorted(c - CS * 16 for c in f.body(CS * 16 + START, CS)[1])


class MaskedTable(unittest.TestCase):
    def test_mask_bounds_the_table(self):
        # shl di,1 / and di,7 / mov si,[115Ch] / call [di+400h] / ret
        self.assertEqual(calls('d1e7 83e707 8b365c11 ff950004 c3'), ARMS)

    def test_no_mask_no_guess(self):
        self.assertEqual(calls('d1e7 8b365c11 ff950004 c3'), [])

    def test_index_changed_after_the_mask(self):
        # and di,7 / add di,20h / call [di+400h] / ret
        self.assertEqual(calls('83e707 83c720 ff950004 c3'), [])

    def test_index_changed_without_a_first_operand(self):
        for change in ('97', '87c7', '87f8',                       # xchg ax,di, both ways round
                       'af', 'ae', 'f2ae', 'ab', 'aa', 'f3ab', 'a5', 'a4', 'a7', 'a6', '6d', '61', '5f',
                       '66ab', '6697', '665f'):
            self.assertEqual(calls('83e707' + change + 'ff950004 c3'), [], change)

    def test_a_mask_that_is_no_bound(self):
        self.assertEqual(calls('83e7fe ff950004 c3'), [])          # and di, FFFEh


class HandedOnPointer(unittest.TestCase):
    def test_far_pointer_of_its_own_segment(self):
        self.assertEqual(calls('b80002 0e 50 c3'), [ARMS[0]])      # mov ax,200h / push cs / push ax

    def test_a_number_pushed_alone(self):
        self.assertEqual(calls('b80002 50 c3'), [])

    def test_zeroed_data_is_no_routine(self):
        self.assertEqual(calls('b80003 0e 50 c3'), [])


if __name__ == '__main__':
    unittest.main()
