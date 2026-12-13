"""tools/ci_games.sh joins the owner's installers in a temporary folder and unpacks them with
innoextract (no game files: join.sh and innoextract are stand-ins made here). The joined installers
are the games themselves: the temporary folder goes whether the unpacking worked or not."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
JOIN = '#!/bin/sh\nfor g in sl rav; do echo "installer of $g" > "$1/$g.exe"; done\n'
INNOEXTRACT = """#!/bin/sh
# innoextract -s -d DIR INSTALLER: "unpacks" a DSUN.EXE (and Ravager's game.gog), or fails as $INNO_FAILS says
[ -z "$INNO_FAILS" ] || { echo "innoextract: $4: not an installer" >&2; exit 1; }
echo game > "$3/DSUN.EXE"; echo cd > "$3/game.gog"
"""


class CiGames(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='cigames-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('install', 'bin', 'tmp'):
            (self.root / d).mkdir()
        (self.root / 'install' / 'join.sh').write_text(JOIN)
        tool = self.root / 'bin' / 'innoextract'
        tool.write_text(INNOEXTRACT)
        tool.chmod(0o755)

    def run_script(self, **env):
        env = dict(os.environ, PATH=f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}",
                   TMPDIR=str(self.root / 'tmp'), **env)
        return subprocess.run(['sh', str(REPO / 'tools' / 'ci_games.sh'), str(self.root / 'install'),
                               str(self.root / 'game')], capture_output=True, text=True, env=env)

    def left_behind(self):
        return sorted(str(p.relative_to(self.root / 'tmp')) for p in (self.root / 'tmp').rglob('*'))

    def test_both_games_unpacked(self):
        out = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertTrue((self.root / 'game' / 'ds1' / 'DSUN.EXE').is_file())
        self.assertTrue((self.root / 'game' / 'ds2' / 'game.gog').is_file())
        self.assertEqual(self.left_behind(), [])

    def test_failed_unpack_leaves_no_installer_behind(self):
        out = self.run_script(INNO_FAILS='1')
        self.assertNotEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('not an installer', out.stderr)
        self.assertEqual(self.left_behind(), [])


if __name__ == '__main__':
    unittest.main()
