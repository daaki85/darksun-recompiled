"""tests/run.py's own safety: a replay never touches the contributor's game folders, a failed
engine fails its case, and a misspelled case name is an error (issues #179, #182). No game needed:
a stand-in program plays the replay."""
import os
import shutil
import stat
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tests'))
import run  # noqa: E402


class Runner(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='runtest-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('game/ds1', 'game/ds2', 'tests/cases', 'tests/ref'):
            (self.root / d).mkdir(parents=True)
        self.files = {'game/ds1/SAVE07.SAV': b'an unrelated slot', 'game/ds1/SAVE02.SAV': b'a colliding slot',
                      'game/ds1/CHARSAVE.GFF': b'sl roster', 'game/ds2/CHARSAVE.GFF': b'ravager roster',
                      'tests/ref/arena.sav': b'the transfer case save'}
        for name, data in self.files.items():
            (self.root / name).write_bytes(data)
        patcher = mock.patch.object(run, 'ROOT', str(self.root))
        patcher.start()
        self.addCleanup(patcher.stop)

    def engine(self, body):
        path = self.root / 'engine.sh'
        path.write_text('#!/bin/sh\n' + body + '\n')
        path.chmod(path.stat().st_mode | stat.S_IEXEC)
        return str(path)

    def test_failed_replays_keep_the_saves_and_rosters(self):
        cases = []
        for name in ('save2-load', 'transfer'):
            shutil.copy(REPO / 'tests' / 'cases' / f'{name}.toml', self.root / 'tests' / 'cases')
            cases.append(str(self.root / 'tests' / 'cases' / f'{name}.toml'))
        # (a program that writes a save of its own, and fails)
        with mock.patch.object(run, 'DSUN', self.engine('echo made > game/ds1/SAVE09.SAV; exit 3')):
            for jobs in (1, 2):
                results = {name: problems for name, problems, _ in run.run_cases(cases, jobs, False)}
                self.assertEqual(set(results), {'save2-load', 'transfer'})
                self.assertTrue(all(results.values()))
                for name, data in self.files.items():
                    self.assertEqual((self.root / name).read_bytes(), data, name)
                self.assertFalse((self.root / 'game/ds1/SAVE09.SAV').exists())

    def test_engine_exit_code_fails_the_case(self):
        case = self.root / 'tests' / 'cases' / 'exits.toml'
        case.write_text('seconds = 1\nlog_has = ["all done"]\n')
        with mock.patch.object(run, 'DSUN', self.engine('echo "all done" >&2; exit 17')):
            [(name, problems, _)] = list(run.run_cases([str(case)], 1, False))
        self.assertEqual(problems, ['the program exited with code 17, wanted 0'])
        case.write_text('seconds = 1\nlog_has = ["all done"]\nexit = 17\n')
        with mock.patch.object(run, 'DSUN', self.engine('echo "all done" >&2; exit 17')):
            [(name, problems, _)] = list(run.run_cases([str(case)], 1, False))
        self.assertEqual(problems, [])

    def test_unknown_case_names(self):
        cases = sorted(str(p) for p in (REPO / 'tests' / 'cases').glob('*.toml'))
        self.assertEqual(run.unknown_names(['intro', 'misspelled-menu'], cases), ['misspelled-menu'])
        self.assertEqual(run.unknown_names(['intro'], cases), [])


if __name__ == '__main__':
    unittest.main()
