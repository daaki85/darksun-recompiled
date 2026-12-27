"""The picker's line that a newer version is out (runtime/new_release.c), and the question behind it (tools/release_check.py).

GitHub itself is never asked here: a server of the test's own answers, well, badly, slowly or not at all. The picker's
tests need the module-free executable in DS_METER_EXE (as test_prepare.py does), Xvfb and xdotool."""
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import release_check  # noqa: E402

EXE = os.environ.get('DS_METER_EXE')
SHOTS = os.environ.get('DS_NEWS_SHOTS')                    # (a folder: the picker's pictures are kept there)
PAGE = 'https://github.com/daaki85/darksun-recompiled/releases/tag/'
VERSION = (ROOT / 'packaging/version.txt').read_text().strip()


class Answers:
    """A server that answers each question with TEXT, a piece at a time with EVERY seconds between."""
    def __init__(self, test, text, every=0):
        self.asked, self.listener = [], socket.create_server(('127.0.0.1', 0))
        test.addCleanup(self.listener.close)
        self.at = 'http://127.0.0.1:%d/' % self.listener.getsockname()[1]
        threading.Thread(target=self.serve, args=(text.encode('latin-1'), every), daemon=True).start()

    def serve(self, text, every):
        while True:
            try:
                got, _ = self.listener.accept()
            except OSError:
                return
            with got:
                self.asked.append(got.recv(65536).decode('latin-1'))
                try:
                    piece = 1 if every else len(text) or 1
                    for i in range(0, len(text) or 1, piece):
                        got.sendall(text[i:i + piece])
                        time.sleep(every)
                except OSError:
                    pass


def sends_to(address):
    return f'HTTP/1.1 302 Found\r\nLocation: {address}\r\nContent-Length: 0\r\n\r\n'


class Question(unittest.TestCase):
    def newest(self, text, every=0):
        server = Answers(self, text, every)
        self.server = server
        address = f'{server.at}daaki85/darksun-recompiled/releases/latest'
        with mock.patch.object(release_check, 'page', return_value=address), mock.patch.object(release_check, 'TIMEOUT', 0.5), \
                mock.patch.dict(os.environ, {'no_proxy': '*'}):
            return release_check.newest('darksun-recompiled')

    def test_the_address_it_is_sent_to_has_the_version(self):
        self.assertEqual(self.newest(sends_to(PAGE + 'v0.3.2-alpha')), '0.3.2')
        self.assertEqual(self.newest(sends_to(PAGE + 'v0.10.0')), '0.10.0')

    def test_nothing_is_sent_about_the_player(self):
        self.newest(sends_to(PAGE + 'v0.3.2'))
        self.assertEqual(len(self.server.asked), 1)          # (the page itself is not fetched)
        lines = self.server.asked[0].split('\r\n')
        self.assertEqual(lines[0], 'HEAD /daaki85/darksun-recompiled/releases/latest HTTP/1.1')
        self.assertEqual({line.split(':')[0].lower() for line in lines[1:] if line}, {'accept-encoding', 'host', 'user-agent', 'connection'})
        self.assertIn('User-Agent: Dark-Sun-release-check', lines)

    def test_any_other_answer_is_none(self):
        for address in ('https://github.com/login', 'http://github.com/daaki85/darksun-recompiled/releases/tag/v9.9.9',
                        'https://github.com.example.com/daaki85/darksun-recompiled/releases/tag/v9.9.9',
                        'https://github.com/daaki85/darksun-obsidian-edition/releases/tag/v9.9.9', PAGE + 'v9.9', PAGE + 'v9.9.9/../../x',
                        PAGE + 'v9.9.9-beta', PAGE + 'v99999.9.9', PAGE + 'v9.9.9 is out', PAGE + 'v9.9.9%0a', PAGE + 'v\xb2.0.0', ''):
            self.assertIsNone(self.newest(sends_to(address)), address)
        for text in ('', 'nonsense\r\n\r\n', 'HTTP/1.1 200 OK\r\nContent-Length: 6\r\n\r\nv9.9.9', 'HTTP/1.1 500 No\r\n\r\n',
                     'HTTP/1.1 302 Found\r\n\r\n', 'HTTP/1.1 302 Found\r\n' + 'X: y\r\n' * 500 + '\r\n', 'HTTP/1.1 302 ' + 'a' * 100000):
            self.assertIsNone(self.newest(text), text[:40])

    def test_no_answer_in_time_is_none(self):
        self.assertIsNone(self.newest('', every=2))
        with socket.create_server(('127.0.0.1', 0)) as gone:
            port = gone.getsockname()[1]
        with mock.patch.object(release_check, 'page', return_value=f'http://127.0.0.1:{port}/'), mock.patch.dict(os.environ, {'no_proxy': '*'}):
            self.assertIsNone(release_check.newest('darksun-recompiled'))

    def test_canonical_numbers(self):
        for version in ('00.3.1', '0.03.1', '0.3.01'):
            self.assertIsNone(release_check.numbers(version))
            self.assertIsNone(release_check.in_address('darksun-recompiled', PAGE + 'v' + version + '-alpha'))

    def test_only_a_newer_one_is_told(self):
        for there, mine, told in (('0.3.2', '0.3.1', '0.3.2'), ('0.3.1', '0.3.1', None), ('0.3.0', '0.3.1', None), ('0.10.0', '0.9.9', '0.10.0'),
                                  (None, '0.3.1', None), ('0.3.2', 'mine', None)):
            with mock.patch.object(release_check, 'newest', return_value=there):
                self.assertEqual(release_check.newer('darksun-recompiled', mine), told, (there, mine))


class Version(unittest.TestCase):
    def test_it_is_the_newest_notes(self):
        """docs/releases has a page for each release, the next one's too: packaging/version.txt goes up with it."""
        notes = [tuple(map(int, m.groups())) for p in (ROOT / 'docs/releases').glob('v*.md') if (m := re.match(r'v(\d+)\.(\d+)\.(\d+)', p.name))]
        self.assertEqual(tuple(map(int, VERSION.split('.'))), max(notes))


@unittest.skipUnless(EXE and os.name != 'nt' and shutil.which('Xvfb') and shutil.which('xdotool'), 'needs module-free dsun, Xvfb and xdotool')
class Picker(unittest.TestCase):
    """The program as a release unpacks it, with a release_check.py of the test's own, and a Loader that notes what it is told."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.program = self.root / 'a' / 'darksun-recompiled'
        for tag, size in (('ds1', 611408), ('ds2', 634416)):
            (self.program / 'game' / tag).mkdir(parents=True)
            (self.program / 'game' / tag / 'DSUN.EXE').write_bytes(b'\0' * size)
        shutil.copy2(EXE, self.program / 'dsun')
        shutil.copytree(ROOT / 'tools', self.program / 'builder/tools', ignore=shutil.ignore_patterns('__pycache__'))
        shutil.copytree(ROOT / 'runtime', self.program / 'builder/runtime')
        shutil.copy2(ROOT / 'packaging/version.txt', self.program / 'builder')
        (self.program / 'builder/python/bin').mkdir(parents=True)
        (self.program / 'builder/python/lib/python3.12/tkinter').mkdir(parents=True)
        (self.program / 'builder/python/lib/python3.12/tkinter/__init__.py').write_text('')
        (self.program / 'builder/python/bin/python3').symlink_to(sys.executable)
        loader = self.program / 'obsidian-edition/dsloader'
        loader.mkdir(parents=True)
        (loader / '__main__.py').write_text("import json, os\njson.dump(os.environ.get('DS_NEW_RELEASE'), open('told.json', 'w'))\n")
        (loader / '__init__.py').write_text('__version__ = "3.0.1"\n')
        browser = self.root / 'bin' / 'xdg-open'
        browser.parent.mkdir()
        browser.write_text(f'#!/bin/sh\necho "$1" >> {self.root}/opened\n')
        browser.chmod(0o755)
        r, w = os.pipe()
        x = subprocess.Popen(['Xvfb', '-displayfd', str(w), '-screen', '0', '1280x800x24', '-nolisten', 'tcp'], pass_fds=(w,), stderr=subprocess.DEVNULL)
        self.addCleanup(x.wait)
        self.addCleanup(x.terminate)
        os.close(w)
        with os.fdopen(r) as number:
            self.env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'RECOMPLAUNCHER_DATA', 'PYTHON', 'DS_NEW_RELEASE')}
            self.env.update(DISPLAY=':' + number.readline().strip(), SDL_VIDEODRIVER='x11', HOME=str(self.root),
                            PATH=f"{browser.parent}:{os.environ['PATH']}")

    def start(self, answer, *args, **env):
        """The picker, up, with ANSWER as release_check.py's program."""
        (self.program / 'builder/tools/release_check.py').write_text(answer)
        self.log = self.root / 'log.txt'
        with open(self.log, 'w') as f:
            self.running = subprocess.Popen([str(self.program / 'dsun'), *args], cwd=self.root, env={**self.env, **env}, stdout=f, stderr=f)
        self.addCleanup(self.running.wait)
        self.addCleanup(self.running.kill)
        if '--data' in args:                                 # (its log is there, then)
            self.log = Path(args[args.index('--data') + 1]) / 'dsun.log'
            self.until(self.log.exists)
        self.until(lambda: '[picker] up' in self.log.read_text())
        time.sleep(0.5)

    def until(self, there, seconds=15):
        end = time.time() + seconds
        while not there():
            self.assertLess(time.time(), end, self.log.exists() and self.log.read_text())
            time.sleep(0.05)

    def tool(self, *args):
        return subprocess.run(['xdotool', *args], env=self.env, capture_output=True, text=True).stdout

    def click(self, x, y_from_foot):
        """At X and so far above the foot, in the picker's own window."""
        window = self.tool('search', '--name', '^Dark Sun Recompiled$').split()[0]
        height = int(re.search(r'HEIGHT=(\d+)', self.tool('getwindowgeometry', '--shell', window))[1])
        self.tool('mousemove', '--window', window, str(x), str(height - y_from_foot))
        time.sleep(0.2)
        self.tool('click', '1')
        time.sleep(0.4)

    def shot(self, name):
        if SHOTS:
            time.sleep(0.4)
            subprocess.run(['import', '-window', 'root', '-trim', str(Path(SHOTS) / name)], env=self.env, check=True)

    def told(self):
        path = self.program / 'obsidian-edition/told.json'
        self.until(lambda: path.exists() and path.read_text())
        return json.loads(path.read_text())

    NEWS = "import sys\nassert sys.argv[1:] == ['darksun-recompiled', '%s'], sys.argv\nprint('0.3.9')\n" % VERSION
    OUT = 'a newer version is out: 0.3.9'

    def test_the_line_its_page_and_the_loader_told(self):
        self.start(self.NEWS)
        self.until(lambda: self.OUT in self.log.read_text())
        self.shot('picker-new-version.png')
        self.click(290, 63)
        self.until((self.root / 'opened').exists)
        self.assertEqual((self.root / 'opened').read_text(), 'https://github.com/daaki85/darksun-recompiled/releases/latest\n')
        self.assertIsNone(self.running.poll())               # (the picker stays)
        self.tool('key', 'Return')
        self.assertEqual(self.told(), '1')

    def test_stop_telling_me(self):
        self.start(self.NEWS)
        self.until(lambda: self.OUT in self.log.read_text())
        time.sleep(0.4)
        self.click(440, 63)
        self.shot('picker-stopped.png')
        self.assertIn('newversion=0', (self.program / 'dsun.ini').read_text().splitlines())
        self.tool('key', 'Return')
        self.assertEqual(self.told(), '0')
        (self.program / 'obsidian-edition/told.json').unlink()
        self.start("open(__file__ + '.asked', 'w')\n" + self.NEWS)      # (and the next start asks nobody)
        self.tool('key', 'Return')
        self.assertEqual(self.told(), '0')
        self.assertFalse((self.program / 'builder/tools/release_check.py.asked').exists())

    def test_bad_installed_version_never_asks(self):
        (self.program / 'builder/version.txt').write_bytes(b'0.3.1-extra\n')
        self.start("open(__file__ + '.asked', 'w')\n" + self.NEWS)
        self.tool('key', 'Return')
        self.assertIsNone(self.told())
        self.assertFalse((self.program / 'builder/tools/release_check.py.asked').exists())

    def test_no_answer_is_no_line_and_no_wait(self):
        """No internet, a broken program, one that never ends, and answers that are no version."""
        for answer in ("print('0.3.2.4')", "print('0.3.2-alpha')", "print('0.03.2')", "print('+0.3.2')",
                       "print('0.3.2\\x00extra')", "print('0.3.2\\n0.3.3')", "print('0.3.12345')",
                       '', 'raise SystemExit(1)', "print('9.9.9' * 20)", "print('<b>9.9</b>')", 'import time\ntime.sleep(600)',
                       "import sys, time\nsys.stdout.write('0.3.')\nsys.stdout.flush()\ntime.sleep(600)"):
            with self.subTest(answer=answer):
                (self.program / 'obsidian-edition/told.json').unlink(missing_ok=True)
                self.start(answer)
                before = time.time()
                self.tool('key', 'Return')
                self.assertIsNone(self.told())               # (so the Loader asks for itself)
                self.assertLess(time.time() - before, 5)
                self.running.wait(20)
                self.assertNotIn('newer version', self.log.read_text())
                self.assertNotIn(str(self.program), subprocess.run(['pgrep', '-af', 'release_check'], capture_output=True, text=True).stdout)

    def test_a_launcher_s_start_asks_nobody(self):
        self.start("open(__file__ + '.asked', 'w')\n" + self.NEWS, '--data', str(self.root / 'data'))
        time.sleep(1)
        self.assertFalse((self.program / 'builder/tools/release_check.py.asked').exists())
        self.tool('key', 'Escape')
        self.running.wait(10)


if __name__ == '__main__':
    unittest.main()
