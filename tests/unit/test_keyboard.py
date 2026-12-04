"""Exercise SDL make/break pairs and BIOS words on the Linux build host."""
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import unittest


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('sdl2-config'), 'needs Linux and SDL2 headers')
class Keyboard(unittest.TestCase):
    def test_keypad(self):
        self.build_and_run('keyboard.c')

    def test_dialogue_digits(self):
        self.build_and_run('keyboard_ui.c')

    def build_and_run(self, name):
        source = Path(__file__).with_name(name)
        root = source.resolve().parents[2]
        flags = shlex.split(subprocess.check_output(['sdl2-config', '--cflags', '--libs'], text=True))
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp, 'keyboard')
            subprocess.run(['cc', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                            '-I' + str(root / 'third_party/pcrecomp/runtime/recomp16'),
                            str(source), *flags, '-o', str(binary)], check=True)
            subprocess.run([binary], check=True)
