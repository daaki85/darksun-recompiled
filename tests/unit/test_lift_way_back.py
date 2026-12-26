"""A helper routine that pops its way back and jumps to it: the lifted jump leaves CS:IP at its target, so the caller,
which asks CS:IP where the callee went, carries on. No game needed."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from dsimage import Decoder    # noqa: E402  (first: it sets up pcrecomp's paths)
from lift import SiteLifter    # noqa: E402


def lifted(code, helper=True):
    lf = SiteLifter({}, set(), 0xB010, real_returns=helper)
    lf.dispatch = True
    lf.lift_instruction(Decoder(code + bytes(16), base_offset=0).decode_one(), 0)
    return ' '.join(lf.output)


class WayBack(unittest.TestCase):
    def test_a_near_jump_sets_cs_and_ip_first(self):
        # (`jmp dx`: DSCLOG's REC_FRAME; `jmp word [cs:1234h]`: DSCLOG2's PP_DRAW, whose second button beside Turn
        # Undead ended the game, 2026-12-26)
        for code in (b'\xFF\xE2', b'\x2E\xFF\x26\x34\x12'):
            with self.subTest(code.hex()):
                text = lifted(code)
                self.assertIn('cpu->ip = _t;', text)
                self.assertLess(text.index('cpu->ip = _t;'), text.index('recomp_dispatch('))

    def test_other_jumps_are_left_as_they_were(self):
        # (a far jump has its own segment; the game's own code pushes a stand-in, not the real way back)
        for code, helper in ((b'\x2E\xFF\x2E\x34\x12', True), (b'\x2E\xFF\x26\x34\x12', False)):
            with self.subTest(code.hex(), helper=helper):
                text = lifted(code, helper)
                self.assertIn('recomp_dispatch(', text)
                self.assertNotIn('cpu->ip = _t;', text)


if __name__ == '__main__':
    unittest.main()
