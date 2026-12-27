"""tools/build_image.py's AC_LIMIT: the effects' limit on the armour class is set for a creature without the effect too,
and nothing else of the routine changes (no game files: the routine's own bytes, as both games have them)."""
import sys
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import build_image  # noqa: E402

WORK = '8bd03d05007e0d05fbffbb030099f7fb8bd0eb0233d2b805002bc28946fc'
GAMES = {'ds1': bytes.fromhex('f646f910742e6a3cff76069a5200980583c404' + WORK + '897efe'),
         'ds2': bytes.fromhex('f646f901742e6a68ff76069a5200080683c404' + WORK + '8976fe')}


class AcLimit(unittest.TestCase):
    def test_both_games(self):
        for tag, was in GAMES.items():
            with self.subTest(tag):
                mem = bytearray(b'\xcc'*7 + was + b'\xcc'*7)
                self.assertEqual(build_image.ac_limit(mem), '00007')
                now = bytes(mem[7:-7])
                self.assertEqual(len(now), len(was))
                self.assertEqual((bytes(mem[:7]), bytes(mem[-7:])), (b'\xcc'*7, b'\xcc'*7))
                self.assertEqual(now[:4] + now[6:19], was[:4] + was[6:19])   # (the far call where DOS relocates it)
                # without the effect: past the work, to "mov ax,7000h / mov [bp-4],ax" and the bonus
                no_effect = 6 + now[5]
                self.assertEqual(now[no_effect:no_effect + 9], b'\xb8\x00\x70\x89\x46\xfc' + was[-3:])
                self.assertEqual(now[no_effect - 2:no_effect], b'\xeb\x03')   # (with it: past the 7000h)

    def test_left_alone(self):
        """None or two of them (another release of the game, or the mod's own mend): nothing changes."""
        for was in (b'\x90'*64, GAMES['ds1']*2):
            mem = bytearray(was)
            self.assertIsNone(build_image.ac_limit(mem))
            self.assertEqual(bytes(mem), was)


if __name__ == '__main__':
    unittest.main()
