"""tools/build_compiler.py's lighten_giants: a translated routine past GIANT_FUNCTION characters of C is
compiled at -Og, the rest of its file at -O1. The mod's helper and game have a few routines of 400 to
800 KB of C, and GCC took 4 to 5 minutes on each of the two files holding them at -O1 (2026-12-15)."""
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import build_compiler  # noqa: E402


def routine(name, body_lines):
    return f'void ds1o_fn_{name}(CPU *cpu)\n{{\n' + '    cpu->ax = cpu->bx;\n' * body_lines + '}\n\n'


class Giants(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='giants-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.obj = self.root / 'obj'
        self.obj.mkdir()
        patch = mock.patch.object(build_compiler, 'GIANT_FUNCTION', 2000)
        patch.start()
        self.addCleanup(patch.stop)

    def write(self, name, text):
        p = self.root / name
        p.write_text(text)
        return str(p)

    def test_only_the_giant_routines_are_marked(self):
        text = '#include "recomp_all.h"\n\n' + routine('0A5BE', 200) + routine('0A700', 5) + routine('C00B0', 150)
        src = self.write('recomp_006.c', text)
        path, n = build_compiler.lighten_giants(src, str(self.obj))
        self.assertEqual(n, 2)
        self.assertEqual(path, str(self.obj / 'recomp_006.c'))
        copy = Path(path).read_text().splitlines()
        self.assertEqual(copy[0], '#line 1 "recomp_006.c"')
        marked = [line for line in copy if line.startswith('__attribute__')]
        self.assertEqual(marked, ['__attribute__((optimize("Og"))) void ds1o_fn_0A5BE(CPU *cpu)',
                                  '__attribute__((optimize("Og"))) void ds1o_fn_C00B0(CPU *cpu)'])
        # the copy's lines are the source's, one for one (so the compiler's line numbers hold)
        self.assertEqual(len(copy) - 1, len(text.splitlines()))
        self.assertEqual(Path(src).read_text(), text, 'the generated file is left as it is')

    def test_a_file_with_none_is_compiled_as_it_is(self):
        src = self.write('recomp_001.c', routine('01000', 5) * 3)
        self.assertEqual(build_compiler.lighten_giants(src, str(self.obj)), (src, 0))
        self.assertEqual(os.listdir(self.obj), [])

    def test_sound_drivers_and_other_files_are_left_alone(self):
        src = self.write('drv_11.c', routine('0A5BE', 200))
        self.assertEqual(build_compiler.lighten_giants(src, str(self.obj)), (src, 0))

    def test_a_giant_s_compile_starts(self):
        """The compile of a file with a giant routine starts and build.log names the file (12-22: the note's
        log() was the compiler's open log file, and every such build stopped there)."""
        src = self.write('recomp_006.c', routine('0A5BE', 200))
        said = []
        with mock.patch.object(build_compiler, 'log', said.append):
            r = build_compiler.start_compile([sys.executable, '-c', 'print("made")'], [], str(self.root), src,
                                         str(self.obj / 'recomp_006.o'), '-O1', [])
            self.addCleanup(r['log'].close)
            self.assertEqual(r['process'].wait(60), 0)
        self.assertEqual(said, ['recomp_006.c: 1 routines over 2 KB of C at -Og\n'])
        self.assertIn('made', (self.obj / 'recomp_006.o.log').read_text())


if __name__ == '__main__':
    unittest.main()
