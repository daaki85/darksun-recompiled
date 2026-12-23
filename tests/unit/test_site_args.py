"""OWN SPELLS' sites carry the site's number and a place byte, in both games: both are stepped over."""
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from build_image import WOTR_SIZE, mod_sites


class SiteArgs(unittest.TestCase):
    def skip(self, code, original, sequel=True):
        code = bytes.fromhex(code)
        site = SimpleNamespace(name='a_site', offset=4, replacement=code, original=bytes.fromhex(original))
        loader = SimpleNamespace(gamepatch=SimpleNamespace(PATCHES=[site], VEC_CR_SPELLS=0x98, CAST_LIST_SITE=0xDC),
                                 ravager=SimpleNamespace(PATCHES=[site]))
        exe = (bytes(4) + code).ljust(WOTR_SIZE if sequel else 32, b'\x90')
        with patch.dict(sys.modules, dsloader=loader), patch.object(sys, 'path', sys.path.copy()):
            sites, _, _ = mod_sites('.', exe, 0, 0x2000, [])
        return sites['02004']['skip']

    def test_own_spells_place(self):
        self.assertEqual(self.skip('cdf5bc0190', '26c45f1490'), 2)
        self.assertEqual(self.skip('cd98dc0090', '268b971001', sequel=False), 2)

    def test_a_number_alone(self):
        self.assertEqual(self.skip('cdf55c', '83c404'), 1)
        self.assertEqual(self.skip('cd98c5', '83c404', sequel=False), 1)
