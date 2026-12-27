"""Empty data is never taken for a routine: `00 00` decodes (add [bx+si],al), and a list's address in the
middle of zeros, or a driver's guessed one, became the biggest routines of the build, 830 KB of C the
largest, which took GCC longer than anything else (2026-12-27)."""
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
try:
    import find_funcs                  # noqa: E402
    import lift                        # noqa: E402
    import lift_drivers                # noqa: E402
except ImportError:                    # (pcrecomp's submodule not here)
    find_funcs = None

RETF, NOP = b'\xCB', b'\x90'


@unittest.skipIf(find_funcs is None, 'needs the pcrecomp submodule')
class EmptyData(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='empty-'))
        self.addCleanup(shutil.rmtree, self.root, True)

    def test_a_listed_address_in_zeros_is_skipped(self):
        mem = bytearray(0x400)
        mem[0x100:0x102] = NOP + RETF                       # the entry
        mem[0x110:0x112] = NOP + RETF                       # a routine only the list names
        mem[0x300:0x301] = RETF                             # what the zeros run on into
        (self.root / 'image.bin').write_bytes(mem)
        (self.root / 'layout.json').write_text(json.dumps(dict(
            code_segments=[dict(seg=0, size=0x400)], modules=[], entry=dict(cs=0, ip=0x100), dgroup=0,
            load_seg=0, exe_size=0, relocs=[])))
        (self.root / 'misses.txt').write_text('00110\n00200\n')
        find_funcs.main([str(self.root)])
        self.assertEqual(sorted(json.loads((self.root / 'functions.json').read_text())), ['00100', '00110'])

    def test_a_drivers_guess_that_runs_through_zeros_is_dropped(self):
        blob = bytearray(0x200)
        blob[0:2] = (0x20).to_bytes(2, 'little')            # its table: function 64h at 40h
        blob[0x20:0x26] = b'\x64\x00\x40\x00\xFF\xFF'
        blob[0x40:0x47] = b'\xB8\x80\x00\xBB\x60\x00' + RETF     # mov ax,80h / mov bx,60h: two guesses
        blob[0x60:0x62] = b'\x50' + RETF                   # a routine (push ax / retf)
        blob[0x80] = 0x50                                   # data that starts like one, then zeros
        blob[0x1F0:0x1F1] = RETF
        n, _, _ = lift_drivers.lift_driver(1, bytes(blob), str(self.root))
        text = (self.root / 'drv_01.c').read_text()
        self.assertEqual(n, 2)
        self.assertIn('_drv01_0060(CPU *cpu)', text)
        self.assertNotIn('_drv01_0080', text)


@unittest.skipIf(find_funcs is None, 'needs the pcrecomp submodule')
class Files(unittest.TestCase):
    def test_a_file_holds_so_many_routines_or_so_much_c(self):
        small, big = 'x' * 10, 'y' * lift.CHUNK_SIZE
        self.assertEqual([len(f) for f in lift.in_files([small] * (2 * lift.CHUNK + 1))], [lift.CHUNK, lift.CHUNK, 1])
        self.assertEqual(lift.in_files([small, big, small]), [[small], [big], [small]])
        half = 'z' * (lift.CHUNK_SIZE // 2)
        self.assertEqual([len(f) for f in lift.in_files([half] * 5)], [2, 2, 1])
        self.assertEqual(lift.in_files([]), [])


if __name__ == '__main__':
    unittest.main()
