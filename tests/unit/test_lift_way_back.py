"""A helper routine that pops its way back and jumps to it: the lifted jump leaves CS:IP at its target, so the caller,
which asks CS:IP where the callee went, carries on. No game needed."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from dsimage import Decoder    # noqa: E402  (first: it sets up pcrecomp's paths)
from lift import SiteLifter, add_entries    # noqa: E402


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

    def test_the_game_s_routine_comes_back_to_the_call(self):
        """`push cs / call far_game / dw SEG, OFF`: the game's retf goes to past the words, and this call goes on there. Run
        as a function of its own, SHAPE_PLAY's loop went one call deeper each turn (2026-12-26)."""
        call, far = b'\xE8\x0D\x00', 0xB0110                 # (to 0010h)
        for far_call, listed in ((far, True), (None, False)):
            with self.subTest(far_call=far_call):
                lf = SiteLifter({far: 'far_game'}, set(), 0xB010, real_returns=True, far_call=far_call)
                inst = Decoder(call + bytes(16), base_offset=0).decode_one()
                inst.length += 4                            # (DsImage.decode_at's, from inline_args)
                lf.lift_instruction(inst, 0xB0100)
                text = ' '.join(lf.output)
                self.assertIn('push16(cpu, 0x0003);', text)
                self.assertIn('if (cpu->ip != 0x0007)', text)
                self.assertEqual(listed, 'recomp_real_return_push(0xB0107)' in text)
                self.assertEqual(listed, 'cpu->ip = 0x0007; } }' in text)


class Entries(unittest.TestCase):
    def test_an_entry_never_hides_a_function_of_its_own(self):
        known = {0x9B4BC: 'fn_9B4BC', 0x9B4D7: 'fn_9B4D7'}
        add_entries(known, {0x9B4D7: 'fn_9B4BC__at_2D17', 0x9B4E0: 'fn_9B4BC__at_2D20'})
        self.assertEqual(known, {0x9B4BC: 'fn_9B4BC', 0x9B4D7: 'fn_9B4D7', 0x9B4E0: 'fn_9B4BC__at_2D20'})


if __name__ == '__main__':
    unittest.main()
