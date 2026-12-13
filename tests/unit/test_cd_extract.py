"""tools/cd_extract.py writes the CD's data track as cd.iso beside the output folder and has 7z unpack
it (no game files: two made-up sectors, and a stand-in 7z). The ISO is a copy of the game's CD: it is
removed when 7z fails too, not left beside the game."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SECTOR = bytes(24) + b'D' * 2048 + bytes(280)                  # (sync, header, subheader; data; EDC/ECC)
SEVENZIP = """#!/bin/sh
# 7z x -y -oOUT ISO: "unpacks" the ISO's size into OUT, or fails as $SEVENZIP_FAILS says
[ -z "$SEVENZIP_FAILS" ] || { echo "ERROR: cd.iso: Cannot open the file as archive" >&2; exit 2; }
wc -c < "$4" | tr -d ' ' > "${3#-o}/SIZE.TXT"
"""


class CdExtract(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='cdextract-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        (self.root / 'bin').mkdir()
        (self.root / 'game').mkdir()
        tool = self.root / 'bin' / '7z'
        tool.write_text(SEVENZIP)
        tool.chmod(0o755)
        (self.root / 'game' / 'game.gog').write_bytes(SECTOR * 2 + b'a cut-off sector')

    def run_tool(self, **env):
        env = dict(os.environ, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}", **env)
        return subprocess.run([sys.executable, str(REPO / 'tools' / 'cd_extract.py'), str(self.root / 'game' / 'game.gog'),
                               str(self.root / 'game' / 'cd')], capture_output=True, text=True, env=env)

    def test_data_sectors_unpacked(self):
        out = self.run_tool()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('2 sectors', out.stdout)
        self.assertEqual((self.root / 'game' / 'cd' / 'SIZE.TXT').read_text().strip(), '4096')
        self.assertFalse((self.root / 'game' / 'cd.iso').exists())

    def test_failed_unpack_leaves_no_iso(self):
        out = self.run_tool(SEVENZIP_FAILS='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertFalse((self.root / 'game' / 'cd.iso').exists())


if __name__ == '__main__':
    unittest.main()
