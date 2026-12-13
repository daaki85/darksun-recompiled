"""Every file the workflows and the tools' scripts download (curl or wget, to a file) is checked
against a SHA-256 before anything of it runs or is packed: the line after the download is a
`sha256sum -c` that names the file. The Windows jobs took innoextract's zip from its release page and
ran it on the owner's installers with no check. (apt, pacman and dnf check their own packages, and
TinyCC is a git commit.)"""
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
# Downloads with no check yet, and what each one wants: (file, what `-o` names).
UNCHECKED = {
    # Python's embeddable zip, which a release carries: python.org could not be reached from the machine
    # the checks were added on (2026-12-13), and a checksum is never guessed. Wanted: the SHA-256 of
    # python-$PY_VERSION-embed-amd64.zip as python.org's release page gives it, and a check of the
    # download (not of a zip given as PYTHON_ZIP).
    ('tools/setup_builder_tools.sh', '$Z'),
    # SDL2's MinGW package, whose SDL2.dll a release carries.
    ('tools/setup_mingw_sdl.sh', 'sdl2.tar.gz'),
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


if __name__ == '__main__':
    unittest.main()
