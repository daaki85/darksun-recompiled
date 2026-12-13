"""Every file the workflows and the tools' scripts download (curl or wget, to a file) is checked
against a SHA-256 before anything of it runs or is packed: the line after the download is a
`sha256sum -c` that names the file. The Windows jobs took innoextract's zip from its release page and
ran it on the owner's installers with no check, and the release's SDL2.dll came out of a tarball
fetched the same way. (apt, pacman and dnf check their own packages, and TinyCC is a git commit.)"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CURL = '#!/bin/sh\n# curl -sSL -o FILE URL: something else comes down\necho "not the tarball" > "$3"\n'
RECORD = '#!/bin/sh\necho "$(basename "$0") $*" >> "$CALLS"\n'
# Downloads with no check yet, and what each one wants: (file, what `-o` names).
UNCHECKED = {
    # Python's embeddable zip, which a release carries: python.org could not be reached from the machine
    # the checks were added on (2026-12-13), and a checksum is never guessed. Wanted: the SHA-256 of
    # python-$PY_VERSION-embed-amd64.zip as python.org's release page gives it, and a check like
    # setup_mingw_sdl.sh's after the download (not of a zip given as PYTHON_ZIP).
    ('tools/setup_builder_tools.sh', '$Z'),
}
DOWNLOAD = re.compile(r'\b(?:curl|wget)\b.*\s-[A-Za-z]*[oO]\s+(\S+).*https?://')
CHECK = re.compile(r'\bsha256sum\s+(?:-c|--check)\b')
SHA256 = re.compile(r'\b[0-9a-f]{64}\b')


def downloads(path):
    """(the file `-o` names, the checksum of the check that follows or None) for each download in PATH."""
    lines = [line for line in path.read_text().splitlines() if not line.lstrip().startswith('#')]
    for n, line in enumerate(lines):
        found = DOWNLOAD.search(line)
        if not found:
            continue
        name = found.group(1).strip('"\'').rsplit('/', 1)[-1]
        check = next((later for later in lines[n + 1:n + 4] if CHECK.search(later) and name in later), None)
        yield name, check


class Downloads(unittest.TestCase):
    def files(self):
        return sorted([*(REPO / '.github' / 'workflows').glob('*.yml'), *(REPO / 'tools').glob('*.sh'),
                       *(REPO / 'tests').glob('*.sh')])

    def test_every_download_is_checked(self):
        seen, unchecked = 0, set()
        for path in self.files():
            for name, check in downloads(path):
                seen += 1
                if not check:
                    unchecked.add((path.relative_to(REPO).as_posix(), name))
        self.assertGreaterEqual(seen, 5)                                # (the pattern still finds them)
        self.assertEqual(unchecked, UNCHECKED)

    def test_innoextract_has_one_checksum(self):
        """The same zip in three jobs: one checksum, written out in full each time."""
        sums = set()
        for path in self.files():
            text = path.read_text()
            for name, check in downloads(path):
                if name == 'ie.zip' and check:
                    self.assertIn('innoextract-1.9-windows.zip', text)
                    sums.update(SHA256.findall(check))
        self.assertEqual(len(sums), 1, sums)

    def test_a_download_that_is_not_sdl2_installs_nothing(self):
        """tools/setup_mingw_sdl.sh with stand-ins for curl, tar and cp (nothing is fetched or installed
        here): what came down was unpacked and copied into the compiler's folder whatever it was."""
        root = Path(tempfile.mkdtemp(prefix='sdl-'))
        self.addCleanup(shutil.rmtree, root, True)
        for d in ('bin', 'tmp'):
            (root / d).mkdir()
        for name, text in (('curl', CURL), ('tar', RECORD), ('cp', RECORD)):
            (root / 'bin' / name).write_text(text)
            (root / 'bin' / name).chmod(0o755)
        env = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", CALLS=str(root / 'calls.txt'),
                   TMPDIR=str(root / 'tmp'))
        out = subprocess.run(['sh', str(REPO / 'tools' / 'setup_mingw_sdl.sh')], cwd=root, capture_output=True, text=True, env=env)
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('SHA-256 mismatch', out.stderr)
        self.assertFalse((root / 'calls.txt').exists(), 'tar or cp ran on the download')
        self.assertNotIn('installed', out.stdout)
        self.assertEqual(list((root / 'tmp').iterdir()), [])            # (the download is not left behind)


if __name__ == '__main__':
    unittest.main()
