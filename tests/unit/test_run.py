"""tests/run.py's own safety: a replay never touches the contributor's game folders, a failed
engine fails its case, a misspelled case name is an error (issues #179, #182), a `changes` check
with nothing to compare fails, and a `writes` check is not met by a file that was there before the
run. No game needed: a stand-in program plays the replay."""
import json
import os
import re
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

    def changes_problems(self, engine, toml='keeps = ["ROSTER.GFF"]\nchanges = ["ROSTER.GFF"]\n', before=None):
        """A case whose `changes` names ROSTER.GFF (BEFORE: the file's bytes before the run, None: no file)."""
        if before is not None:
            (self.root / 'game/ds1/ROSTER.GFF').write_bytes(before)
        case = self.root / 'tests' / 'cases' / 'roster.toml'
        case.write_text('seconds = 1\n' + toml)
        with mock.patch.object(run, 'DSUN', self.engine(engine)):
            [(name, problems, _)] = list(run.run_cases([str(case)], 1, False))
        return problems

    def test_changes_with_no_file_to_compare_fails(self):
        """`changes` names a file the program must rewrite (the transfer utility: Wake of the Ravager's
        roster). With no such file in the game folder the check compared nothing and passed, whatever
        the program did."""
        self.assertEqual(self.changes_problems('exit 0'), ['no ROSTER.GFF in the game folder: the program rewrote none'])

    def test_changes_compares_a_file_keeps_does_not_name(self):
        """Only a file `keeps` named too was compared: one in `changes` alone passed untouched."""
        self.assertEqual(self.changes_problems('exit 0', 'changes = ["ROSTER.GFF"]\n', before=b'the roster'),
                         ['the program left ROSTER.GFF as it was'])
        self.assertEqual((self.root / 'game/ds1/ROSTER.GFF').read_bytes(), b'the roster')

    def test_changes_passes_when_the_file_was_rewritten_or_made(self):
        write = 'echo "four characters" > game/ds1/ROSTER.GFF'
        self.assertEqual(self.changes_problems(write, before=b'the roster'), [])
        self.assertEqual(self.changes_problems('exit 0', before=b'the roster'), ['the program left ROSTER.GFF as it was'])
        (self.root / 'game/ds1/ROSTER.GFF').unlink()
        self.assertEqual(self.changes_problems(write), [])              # (no roster before: the program made it)

    def writes_problems(self, engine):
        """A case whose `writes` names the saves; the game folder has two from before (self.files)."""
        case = self.root / 'tests' / 'cases' / 'saves.toml'
        case.write_text('seconds = 1\nwrites = ["SAVE*.SAV"]\n')
        with mock.patch.object(run, 'DSUN', self.engine(engine)):
            [(name, problems, _)] = list(run.run_cases([str(case)], 1, False))
        return problems

    def test_writes_is_not_met_by_a_file_from_before(self):
        """`writes` names a file the game must have written (save1-write: SAVE*.SAV). A save that was in
        the game folder already (the contributor's own) met it, whatever the program did."""
        self.assertEqual(self.writes_problems('exit 0'), ['the game did not write SAVE*.SAV'])

    def test_writes_is_met_by_a_new_file_or_one_written_again(self):
        self.assertEqual(self.writes_problems('echo arena > game/ds1/SAVE01.SAV'), [])
        self.assertEqual(self.writes_problems('echo arena > game/ds1/SAVE02.SAV'), [])   # (a slot from before, saved over)
        # (the same bytes again, a moment later: written all the same)
        self.assertEqual(self.writes_problems('sleep 0.2; printf "a colliding slot" > game/ds1/SAVE02.SAV'), [])
        for name, data in self.files.items():                           # (and the contributor's files are as they were)
            self.assertEqual((self.root / name).read_bytes(), data, name)

    def test_unknown_case_names(self):
        cases = sorted(str(p) for p in (REPO / 'tests' / 'cases').glob('*.toml'))
        self.assertEqual(run.unknown_names(['intro', 'misspelled-menu'], cases), ['misspelled-menu'])
        self.assertEqual(run.unknown_names(['intro'], cases), [])

    def test_every_case_is_in_one_part(self):
        """The workflow shares the suite between machines (--part): no case may be left out or run twice, and a
        case with `after` stays with the one it follows."""
        cases = sorted(str(p) for p in (REPO / 'tests' / 'cases').glob('*.toml'))
        for count in (1, 3, 5):
            parts = [run.part_of(cases, n + 1, count) for n in range(count)]
            self.assertEqual(sorted(sum(parts, [])), cases)
            for part in parts:
                names = {Path(c).stem for c in part}
                self.assertEqual('save1-write' in names, 'save2-load' in names)

    def test_total_finds_what_the_parts_missed(self):
        cases = ['tests/cases/a.toml', 'tests/cases/b.toml']
        def problems(*parts):
            files = []
            for n, part in enumerate(parts):
                files.append(self.root / f'part-{n}.json')
                files[-1].write_text(json.dumps(part))
            return run.total(files, cases)
        self.assertEqual(problems({'a': True}, {'b': True}), [])
        self.assertEqual(problems({'a': True}, {}), ['b: no part ran it'])
        self.assertEqual(problems({'a': True}, {'a': True, 'b': True}), ['a: ran in 2 parts'])
        self.assertEqual(problems({'a': True, 'b': False}), ['b: failed'])
        self.assertEqual(problems({'a': True, 'b': True, 'old': True}), ['old: no such case here'])

    def test_the_workflow_adds_up_every_part(self):
        """The workflow's suite machines, their number in --part and the lists --total reads are the same parts."""
        text = (REPO / '.github/workflows/build.yml').read_text(encoding='utf-8')
        machines = set(re.findall(r'suite-(\d+)', re.search(r'part: \[(suite.*)\]', text)[1]))
        self.assertEqual(machines, set(re.findall(r'cases/suite-(\d+)\.json', text)))
        self.assertEqual({str(len(machines))}, set(re.findall(r'--part "\$\{PART#suite-\}/(\d+)"', text)))


if __name__ == '__main__':
    unittest.main()
