"""The finder reads a Borland sparse switch whose `mov cx, N` the mod's INT stands in for, the INT
followed by the NOPs of the rest of the bytes it replaced (no game files: the bytes are made here).

Wake of the Ravager's abilities routine switches on the effect with "mov [bp-0Ch],ax / mov cx,9" just
before its case list; DSCLOG2's NS_ABILITY site takes those 6 bytes (INT F5, its number, 3 NOPs). The
`mov cx` was the original's second instruction and the NOPs pushed the INT out of the finder's window,
so the switch was not seen: its arms ran as calls into the middle of the routine, and Adrenalin
Control sent the game astray (a runaway loop, or a far call to 0000:0003 and the program closed,
2026-12-06).

The mod's bigger game menu has its own search in the menu's click routine (gamepatch.big_menu): BX starts a word
before the case list and is stepped before each look, and a number the list lacks can close the menu. Unseen, that
switch's arms ran as calls into the middle of the routine: a click on Character ended the program (2026-12-25).

In a talk's window what a miss does stands between the search and the jump (gamepatch.one_reply_keys), which put the search
out of the finder's twelve instructions: a number key in any talk ended the program (2026-12-27).

The mod's turn of the dying Tarrasque masks the way it faces, `and bl, 7`, where the game compared it with 7. With no
compare the switch was not read, and Wake of the Ravager's last battle ended the program when the Tarrasque died (2027-01-01)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from dsimage import Decoder        # noqa: E402
from find_funcs import Finder      # noqa: E402

CS = 0x1000
START = 0x0100
TABLE = 0x0400
VALUES = [7, 0x62, 2, 0x71, 0x74, 9, 11, 13, 17]          # (the effects with a case)


class FakeImage:
    def __init__(self, mem, int_originals):
        self.mem = mem
        self.int_originals = int_originals
        self.segs = []
        self.stub_target = {}
        self._dec = Decoder(bytes(mem[CS * 16:CS * 16 + 0x10000]), base_offset=CS * 16)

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


def menu_image():
    """The game menu's click routine with the mod's search in it: "mov bx,TABLE-2", then BX stepped before each look."""
    n = len(VALUES)
    code = bytes.fromhex('55 8b ec 6a 01 9a 00 00 00 20 59')           # push bp / mov bp,sp / push 1 / a far call / pop cx
    code += bytes.fromhex('8b 46 08 b9') + n.to_bytes(2, 'little')     # mov ax,[bp+8] / mov cx,n
    code += bytes.fromhex('bb') + (TABLE - 2).to_bytes(2, 'little')    # mov bx,TABLE-2
    code += bytes.fromhex('43 43 2e 3b 07 74 0c e2 f7')                # inc bx, twice / cmp ax,cs:[bx] / je / loop
    code += bytes.fromhex('0b c0 79 0b a3 f3 1c e9 05 00')             # or ax,ax / jns the end / mov [1CF3h],ax / jmp the end
    code += bytes.fromhex('2e ff 67') + bytes([2 * n])                 # jmp cs:[bx+2N]
    return switch_image(code + b'\x90')


def keys_image():
    """A talk's keys as the mod looks them up: a list's search, what a miss does, and only then the jump."""
    n = len(VALUES)
    code = bytes.fromhex('55 8b ec 8b 46 12 b9') + n.to_bytes(2, 'little')         # push bp / mov bp,sp / mov ax,[bp+12h] / mov cx,n
    code += bytes.fromhex('bb') + (TABLE - 2).to_bytes(2, 'little')                 # mov bx,TABLE-2
    code += bytes.fromhex('43 43 2e 3b 07 e0 f9 74 18')                             # inc bx, twice / cmp ax,cs:[bx] / loopne / je the jump
    code += bytes.fromhex('2c 0d 3c 13 76 05 2c 24 98 eb 0b 80 3e 03 55 01 0f 84 03 00 e9 04 00 90')   # a miss: other keys
    code += bytes.fromhex('2e ff 67') + bytes([2 * n])                              # jmp cs:[bx+2N]
    return switch_image(code + b'\x90')


def masked_image(fill='26 0f b6 5f 1f', double='d1 e3'):
    """The dying Tarrasque's turn: BX filled from a byte (FILL), masked to eight ways, doubled, and the jump."""
    code = bytes.fromhex('55 8b ec' + fill + '80 e3 07' + double + '2e ff a7') + TABLE.to_bytes(2, 'little')
    end = START + len(code)
    code += bytes.fromhex('5d cb') + bytes.fromhex('5d cb 90') * 8      # pop bp / retf, and eight arms like it
    arms = [end + 2 + 3 * k for k in range(8)]
    mem = bytearray(0x20000)
    mem[CS * 16 + START:CS * 16 + START + len(code)] = code
    mem[CS * 16 + TABLE:CS * 16 + TABLE + 16] = b''.join(a.to_bytes(2, 'little') for a in arms)
    return FakeImage(mem, {}), arms


def image(original):
    """The routine's switch as the game has it (ORIGINAL) or with the mod's INT in its place."""
    n = len(VALUES)
    code = bytes.fromhex('55 8b ec 98')                                # push bp / mov bp,sp / cbw
    site = START + len(code)
    code += bytes.fromhex('89 46 f4 b9') + n.to_bytes(2, 'little') if original else bytes.fromhex('cd f5 92 90 90 90')
    code += bytes.fromhex('bb') + TABLE.to_bytes(2, 'little')          # mov bx, TABLE
    code += bytes.fromhex('2e 8b 07 3b 46 f4 74 08 83 c3 02 e2 f3')    # cs:[bx] = [bp-0Ch]? next, loop
    code += bytes.fromhex('e9 04 00')                                   # jmp to the default
    code += bytes.fromhex('2e ff 67') + bytes([2 * n])                  # jmp cs:[bx+2N]
    return switch_image(code, {} if original else {CS * 16 + site: bytes.fromhex('89 46 f4 b9') + n.to_bytes(2, 'little')})


def switch_image(code, originals=None):
    """CODE, the routine up to its switch's jump, then its end, the arms and the case list with their places."""
    n = len(VALUES)
    default = START + len(code)
    code += bytes.fromhex('5d cb')                                      # pop bp / retf
    arms = [default + 2 + 3 * k for k in range(n)]
    code += b''.join(bytes.fromhex('5d cb 90') for _ in range(n))       # each arm returns
    mem = bytearray(0x20000)
    mem[CS * 16 + START:CS * 16 + START + len(code)] = code
    table = b''.join(v.to_bytes(2, 'little') for v in VALUES) + b''.join(a.to_bytes(2, 'little') for a in arms)
    mem[CS * 16 + TABLE:CS * 16 + TABLE + len(table)] = table
    return FakeImage(mem, originals or {}), arms


class SwitchUnderSite(unittest.TestCase):
    def tables(self, img, arms):
        f = Finder(img)
        f.entries[CS * 16 + START] = CS
        found = f.body(CS * 16 + START, CS)
        tables = found[0]['tables']
        return tables, arms

    def test_game_switch(self):
        tables, arms = self.tables(*image(original=True))
        self.assertEqual(list(tables.values()), [arms])

    def test_switch_with_the_mods_int_for_mov_cx(self):
        tables, arms = self.tables(*image(original=False))
        self.assertEqual(list(tables.values()), [arms])

    def test_the_mods_game_menu(self):
        tables, arms = self.tables(*menu_image())
        self.assertEqual(list(tables.values()), [arms])

    def test_the_mods_keys_in_a_talk(self):
        tables, arms = self.tables(*keys_image())
        self.assertEqual(list(tables.values()), [arms])

    def test_a_masked_index(self):
        tables, arms = self.tables(*masked_image())
        self.assertEqual(list(tables.values()), [arms])

    def test_a_masked_index_that_bounds_nothing(self):
        for how in (dict(fill='26 8b 5f 1f'), dict(double='d1 e0')):    # (BH left as it was; AX doubled, not BX)
            with self.subTest(how):
                self.assertEqual(self.tables(*masked_image(**how))[0], {})

    def test_a_switch_not_read_is_named(self):
        for (img, arms), unread in ((masked_image(), 0), (masked_image(double='d1 e0'), 1)):
            f = Finder(img)
            f.entries[CS * 16 + START] = CS
            f.funcs = {CS * 16 + START: f.body(CS * 16 + START, CS)[0]}
            self.assertEqual(list(f.unread_switches().values()), [CS * 16 + START] * unread)


if __name__ == '__main__':
    unittest.main()
