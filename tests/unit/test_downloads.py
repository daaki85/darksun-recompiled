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
import zipfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CURL = '#!/bin/sh\n# curl -sSL -o FILE URL: something else comes down\necho "not the tarball" > "$3"\n'
RECORD = '#!/bin/sh\necho "$(basename "$0") $*" >> "$CALLS"\n'
# Downloads with no check yet, and what each one wants: (file, what `-o` names).
UNCHECKED = set()     # (none since 2026-12-14: Python's zip, the last one, is checked now)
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
        self.assertIn(f'innoextract-1.9-windows.zip SHA256={sums.pop()} ', (REPO / 'tools/fetch_innoextract.sh').read_text())

    def test_a_download_that_is_not_innoextract_packs_nothing(self):
        """tools/fetch_innoextract.sh, the release's copy: another file under its name leaves what was there alone."""
        root = Path(tempfile.mkdtemp(prefix='ie-'))
        self.addCleanup(shutil.rmtree, root, True)
        for d in ('bin', 'tmp', 'out'):
            (root / d).mkdir()
        (root / 'out/kept').write_text('')
        (root / 'bin/curl').write_text(CURL)
        (root / 'bin/curl').chmod(0o755)
        env = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", TMPDIR=str(root / 'tmp'))
        for system in ('windows', 'linux'):
            out = subprocess.run(['sh', str(REPO / 'tools/fetch_innoextract.sh'), system, str(root / 'out')],
                                 capture_output=True, text=True, env=env)
            self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
            self.assertIn('SHA-256 mismatch', out.stderr)
            self.assertEqual([p.name for p in (root / 'out').iterdir()], ['kept'])
            self.assertEqual(list((root / 'tmp').iterdir()), [])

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

    def test_a_download_that_is_not_pythons_archive_unpacks_nothing(self):
        """tools/setup_builder_tools.sh in a copy of its own (TinyCC and NASM already made there), with stand-ins
        for curl and tar: Python's archive was unpacked into the release's tools whatever came down."""
        root = Path(tempfile.mkdtemp(prefix='pyzip-'))
        self.addCleanup(shutil.rmtree, root, True)
        for d in ('bin', 'tmp', 'tree/tools', 'tree/build/builder-tools/tcc', 'tree/build/builder-tools/nasm'):
            (root / d).mkdir(parents=True)
        (root / 'tree/build/builder-tools/tcc/tcc.exe').write_text('')
        (root / 'tree/build/builder-tools/nasm/nasm.exe').write_text('')
        shutil.copy(REPO / 'tools' / 'setup_builder_tools.sh', root / 'tree/tools')
        (root / 'tree/tools/fetch_innoextract.sh').write_text('')        # (tested below)
        (root / 'tree/tools/fetch_numpy.sh').write_text('')
        for name, text in (('curl', CURL), ('tar', RECORD)):
            (root / 'bin' / name).write_text(text)
            (root / 'bin' / name).chmod(0o755)
        env = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", CALLS=str(root / 'calls.txt'),
                   TMPDIR=str(root / 'tmp'))
        env.pop('PYTHON_TAR', None)
        out = subprocess.run(['sh', str(root / 'tree/tools/setup_builder_tools.sh')], capture_output=True, text=True, env=env)
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('SHA-256 mismatch', out.stderr)
        self.assertFalse((root / 'calls.txt').exists(), 'tar ran on the download')
        self.assertEqual(list((root / 'tree/build/builder-tools/python').iterdir()) if (root / 'tree/build/builder-tools/python').exists() else [], [])
        self.assertEqual(list((root / 'tmp').iterdir()), [])            # (the download is not left behind)

    def test_an_older_python_left_from_an_earlier_run_is_replaced(self):
        """build/builder-tools/python from an earlier run (3.12.8, before the version moved) was kept because a
        python.exe was there, and the release packed it (Codex's review of #200). A folder with no stamp, or
        another version's, is made again from the pinned archive; one with this version's stamp is kept."""
        root = Path(tempfile.mkdtemp(prefix='pystamp-'))
        self.addCleanup(shutil.rmtree, root, True)
        tools = root / 'tree/build/builder-tools'
        for d in ('bin', 'tmp', 'tree/tools', 'tree/build/builder-tools/tcc', 'tree/build/builder-tools/nasm',
                  'tree/build/builder-tools/python'):
            (root / d).mkdir(parents=True)
        (tools / 'tcc/tcc.exe').write_text('')
        (tools / 'nasm/nasm.exe').write_text('')
        (tools / 'python/python.exe').write_text('3.12.8')
        shutil.copy(REPO / 'tools' / 'setup_builder_tools.sh', root / 'tree/tools')
        (root / 'tree/tools/fetch_innoextract.sh').write_text('')        # (tested below)
        (root / 'tree/tools/fetch_numpy.sh').write_text('')
        for name, text in (('curl', CURL), ('tar', RECORD)):
            (root / 'bin' / name).write_text(text)
            (root / 'bin' / name).chmod(0o755)
        env = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", CALLS=str(root / 'calls.txt'),
                   TMPDIR=str(root / 'tmp'))
        env.pop('PYTHON_TAR', None)
        run = lambda: subprocess.run(['sh', str(root / 'tree/tools/setup_builder_tools.sh')], capture_output=True, text=True, env=env)
        out = run()                                                     # (no stamp: fetched again, here a wrong archive)
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('SHA-256 mismatch', out.stderr)
        text = (REPO / 'tools' / 'setup_builder_tools.sh').read_text()
        version = re.search(r'^PY_VERSION=(\S+)', text, re.M).group(1)
        digest = re.search(r'^PY_SHA256=(\S+)', text, re.M).group(1)
        (tools / 'python.stamp').write_text(f'3.12.8 {"0" * 64}\n')
        self.assertEqual(run().returncode, 1)                           # (another version's stamp: the same)
        (tools / 'python.stamp').write_text(f'{version} {digest}\n')
        out = run()                                                     # (this version's: kept, nothing fetched)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertNotIn('python-build-standalone', out.stdout)
        self.assertEqual((tools / 'python/python.exe').read_text(), '3.12.8')

    def test_a_local_archive_replaced_in_place_is_unpacked_again(self):
        """The local archive's stamp was its path: one replaced at the same path kept the folder of the old one (Codex's
        review of #204). The stamp is its SHA-256 now."""
        root = Path(tempfile.mkdtemp(prefix='pyzip-local-'))
        self.addCleanup(shutil.rmtree, root, True)
        tools = root / 'tree/build/builder-tools'
        for d in ('bin', 'tmp', 'tree/tools', 'tree/build/builder-tools/tcc', 'tree/build/builder-tools/nasm'):
            (root / d).mkdir(parents=True)
        (tools / 'tcc/tcc.exe').write_text('')
        (tools / 'nasm/nasm.exe').write_text('')
        shutil.copy(REPO / 'tools' / 'setup_builder_tools.sh', root / 'tree/tools')
        (root / 'tree/tools/fetch_innoextract.sh').write_text('')        # (tested below)
        (root / 'tree/tools/fetch_numpy.sh').write_text('')
        tar = '#!/bin/sh\n# tar -xzf FILE -C DIR: the "archive" is a text file, its text the python.exe\nmkdir -p "$4/python" && cp "$2" "$4/python/python.exe"\n'
        (root / 'bin/tar').write_text(tar)
        (root / 'bin/tar').chmod(0o755)
        local = root / 'python.tar.gz'
        env = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", TMPDIR=str(root / 'tmp'),
                   PYTHON_TAR=str(local))
        run = lambda: subprocess.run(['sh', str(root / 'tree/tools/setup_builder_tools.sh')], capture_output=True, text=True, env=env)
        local.write_text('A')
        self.assertEqual(run().returncode, 0)
        self.assertEqual((tools / 'python/python.exe').read_text(), 'A')
        local.write_text('B')                                           # (the same path, another archive)
        out = run()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual((tools / 'python/python.exe').read_text(), 'B')
        out = run()                                                     # (the same archive again: kept)
        self.assertNotIn('python-build-standalone', out.stdout)

    def test_the_release_blanks_what_0_2_7s_python_left_in_its_folder(self):
        """The next release is unzipped over the old one: up to 0.2.7 builder/python had python312._pth, which hides
        Lib, with it tkinter (the Loader's window) and the folder a module is run from, and python312.zip, the old
        library, read before Lib. An empty file of each name goes over them."""
        root = Path(tempfile.mkdtemp(prefix='pyover-'))
        self.addCleanup(shutil.rmtree, root, True)
        tools = root / 'tree/build/builder-tools'
        for d in ('tree/tools', 'tree/build/builder-tools/tcc', 'tree/build/builder-tools/nasm', 'tree/build/builder-tools/python'):
            (root / d).mkdir(parents=True)
        for f in ('tcc/tcc.exe', 'nasm/nasm.exe', 'python/python.exe'):
            (tools / f).write_text('')
        shutil.copy(REPO / 'tools' / 'setup_builder_tools.sh', root / 'tree/tools')
        (root / 'tree/tools/fetch_innoextract.sh').write_text('')        # (tested below)
        (root / 'tree/tools/fetch_numpy.sh').write_text('')
        text = (REPO / 'tools' / 'setup_builder_tools.sh').read_text()
        version, digest = (re.search(rf'^{k}=(\S+)', text, re.M).group(1) for k in ('PY_VERSION', 'PY_SHA256'))
        (tools / 'python.stamp').write_text(f'{version} {digest}\n')
        env = {k: v for k, v in os.environ.items() if k != 'PYTHON_TAR'}
        out = subprocess.run(['sh', str(root / 'tree/tools/setup_builder_tools.sh')], capture_output=True, text=True, env=env)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertEqual((tools / 'python/python312._pth').read_bytes(), b'')
        with zipfile.ZipFile(tools / 'python/python312.zip') as z:
            self.assertEqual(z.namelist(), [])

    def test_python_is_not_the_revoked_release(self):
        """3.12.8's Windows programs were signed with a certificate python.org revoked (2025-08-28): Windows may
        refuse the builder's python.exe."""
        text = (REPO / 'tools' / 'setup_builder_tools.sh').read_text()
        version = re.search(r'^PY_VERSION=(\S+)', text, re.M).group(1)
        self.assertNotIn(version, ('3.12.8', '3.13.1'))
        self.assertRegex(text, r'(?m)^PY_SHA256=[0-9a-f]{64}$')
        self.assertNotRegex(text, r'(?m)^PY_SHA256=0{64}$')


if __name__ == '__main__':
    unittest.main()
