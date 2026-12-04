"""The numbered shop interrupt follows two branches inside one Shattered Lands patch."""
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from build_image import mod_sites


class ShopPrice(unittest.TestCase):
    def test_resume_at_short_jump(self):
        code = bytes.fromhex('f7e1 eb04 8bc1 31d2 cd98 c5 eb0d')
        price = SimpleNamespace(name='stack_price_line', offset=4, replacement=code,
                                original=bytes.fromhex('508bc15af7ea8bc8511e68f82e'))
        loader = SimpleNamespace(gamepatch=SimpleNamespace(PATCHES=[price], VEC_CR_SPELLS=0x98))
        with patch.dict(sys.modules, dsloader=loader), patch.object(sys, 'path', sys.path.copy()):
            sites, _, _ = mod_sites('.', bytes(4) + code, 0, 0x2000, [])
        self.assertEqual(sites['0200C']['skip'], 1)
        self.assertEqual(code[8 + 2 + sites['0200C']['skip']], 0xeb)
