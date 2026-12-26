"""tools/build_progress.py's Progress: a build that printed nothing for 9 minutes at "56 of 65
compiled" looked stalled (Daaki, 2026-12-15). The builder now keeps a line at the window's foot moving
every second, puts the same in the window's title, writes progress.json for the mod's Loader, and keeps
each step's time for the next build's estimate on the same PC. No game files: a stand-in compiler."""
import io
import json
import os
import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
sys.path.insert(0, str(REPO / 'tests' / 'unit'))
import build_compiler  # noqa: E402
import build_progress  # noqa: E402
from test_build_compile import FAKE_CC  # noqa: E402


class Tty(io.StringIO):
    def isatty(self):
        return True


class Words(unittest.TestCase):
    def test_clock(self):
        self.assertEqual([build_progress.clock(s) for s in (0, 42, 252, 3723)], ['0:00', '0:42', '4:12', '1:02:03'])

    def test_about(self):
        self.assertEqual(build_progress.about(20), 'under a minute')
        self.assertEqual(build_progress.about(70), 'about 1 minute')
        self.assertEqual(build_progress.about(250), 'about 4 minutes')


class Steps(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildprogress-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.out = self.root / 'build' / 'ds1o'
        self.out.mkdir(parents=True)
        self.p = build_progress.Progress()
        self.p.live = False

    def info(self):
        return json.loads((self.out / 'progress.json').read_text())

    def test_steps_by_their_shares(self):
        keys = ['read', 'plain', 'helper', 'find', 'lift', 'drivers', 'compile', 'done']
        self.p.begin('ds1o', str(self.out), keys)
        for k in keys[:6]:
            self.p.step(k)
        self.p.step('compile')
        self.p.doing('0 of 65 files done, 4 compiling', 0.0)
        before = sum(build_progress.STEP_SHARE[k] for k in keys[:6]) / sum(build_progress.STEP_SHARE[k] for k in keys)
        self.assertAlmostEqual(self.p.fraction(), before)
        self.p.doing('40 of 65 files done, 4 compiling', 0.5)
        self.assertAlmostEqual(self.p.fraction(), before + (1 - before) * 0.5)
        info = self.info()
        self.assertEqual((info['state'], info['step'], info['steps'], info['step_name']), ('running', 7, 8, 'compiling'))
        self.assertEqual(info['game'], 'Shattered Lands (Obsidian Edition)')
        self.assertEqual(info['pid'], os.getpid())

    def test_a_step_with_no_count_creeps_on_but_never_past_its_share(self):
        self.p.begin('ds1', str(self.out.parent / 'ds1'), ['read', 'find', 'compile', 'done'])
        self.p.step('read')
        self.p.step('find')
        start = self.p.fraction()
        self.p.step_t0 -= 10 ** 6                                 # (a very long step)
        end = self.p.fraction()
        shares = [build_progress.STEP_SHARE[k] for k in ('read', 'find', 'compile', 'done')]
        self.assertGreater(end, start)
        self.assertAlmostEqual(end, (shares[0] + shares[1] * 0.9) / sum(shares))

    def test_finish_keeps_this_pcs_times_for_the_next_estimate(self):
        keys = ['read', 'find', 'compile', 'done']
        self.p.begin('ds1o', str(self.out), keys)
        for k in keys:
            self.p.step(k)
        self.p.finish('done')
        self.assertEqual(self.info()['state'], 'done')
        self.assertEqual(self.info()['percent'], 100)
        kept = json.loads((self.out.parent / 'step-times.json').read_text())
        self.assertEqual(set(kept['ds1o']), set(keys))
        later = build_progress.Progress()
        later.live = False
        later.begin('ds1o', str(self.out), keys)
        self.assertEqual(later.share['compile'], max(0.5, kept['ds1o']['compile']))

    def test_a_stopped_build_says_so_in_the_file(self):
        self.p.begin('ds1o', str(self.out), ['read', 'compile', 'done'])
        self.p.step('read')
        self.p.finish('failed')
        self.assertEqual(self.info()['state'], 'failed')
        self.assertFalse((self.out.parent / 'step-times.json').exists())

    def test_the_live_line_is_drawn_and_cleared_on_a_console(self):
        tty = Tty()
        with mock.patch.object(sys, 'stdout', tty):
            self.p.live = True
            self.p.begin('ds1o', str(self.out), ['read', 'compile', 'done'])
            self.p.step('compile')
            self.p.doing('3 of 65 files done, 4 compiling', 0.1)
            self.p.tick(force=True)
            drawn = tty.getvalue()
            self.p.clear_line()
        self.assertIn('step 2 of 3: compiling | 3 of 65 files done, 4 compiling', drawn)
        self.assertTrue(drawn.lstrip('\x1b]0;').count('\r') >= 1)
        self.assertTrue(tty.getvalue().endswith('\r'))
        self.assertEqual(self.p.drawn, 0)

    def test_a_quiet_tool_says_how_far_in_the_scroll_back(self):
        said = []
        with mock.patch.object(build_compiler, 'say', said.append), mock.patch.object(build_compiler, 'QUIET_LIMIT', 0.3), \
                mock.patch.object(build_progress, 'PROGRESS', self.p):
            self.p.begin('ds1', str(self.out.parent / 'ds1'), ['read', 'find', 'compile', 'done'])
            self.p.step('find')
            build_compiler.run_saying([sys.executable, '-c', 'import time; time.sleep(0.8)'])
        self.assertTrue(any(s.startswith('      still working (') and '% in all' in s for s in said), said)


class CompilePart(unittest.TestCase):
    def test_a_big_file_still_running_holds_the_estimate_back(self):
        """The mod's 4 MB file takes most of the compile, alone at the end: four small files done at 10 s
        each (share 1) and the big one (share 23) 30 s in is a sixth of the way, not most of it."""
        size = {'a': 1, 'b': 1, 'c': 1, 'd': 1, 'big': 23}
        running = [{'src': 'big', 'started': 70.0}]
        part = build_compiler.compile_part(40.0, 4, 27, 40.0, size, running, [], 4, now=100.0)
        self.assertAlmostEqual(part, 40 / (40 + 200))

    def test_a_file_past_its_time_is_taken_to_be_half_way(self):
        size = {'a': 1, 'big': 2}
        running = [{'src': 'big', 'started': 0.0}]
        part = build_compiler.compile_part(100.0, 1, 3, 10.0, size, running, [], 4, now=100.0)
        self.assertAlmostEqual(part, 100 / (100 + 50))

    def test_many_files_left_are_spread_over_the_compilers(self):
        size = {f: 1 for f in 'abcdefgh'}
        part = build_compiler.compile_part(10.0, 2, 8, 20.0, size, [], list('cdefgh'), 2, now=10.0)
        self.assertAlmostEqual(part, 10 / (10 + 6 * 10 / 2))

    def test_before_a_file_is_done(self):
        self.assertEqual(build_compiler.compile_part(5.0, 0, 10, 0.0, {}, [], [], 4, now=5.0), 0.0)


class CompileProgress(unittest.TestCase):
    def test_the_compile_reports_files_done_and_ends_at_the_link(self):
        root = Path(tempfile.mkdtemp(prefix='buildprogress-'))
        self.addCleanup(shutil.rmtree, root, True)
        cc = root / 'fakecc.py'
        cc.write_text(FAKE_CC)
        out = root / 'ds1'
        out.mkdir()
        srcs = []
        for i in range(6):
            p = root / f'recomp_{i:03}.c'
            p.write_text('sleep 0.3' + ' ' * (i * 1000))
            srcs.append(str(p))
        seen = []
        p = build_progress.Progress()
        p.live = False
        real_doing = p.doing
        with mock.patch.object(build_progress, 'PROGRESS', p), mock.patch.object(build_compiler, 'say', lambda s: None), \
                mock.patch.dict(os.environ, {'DS_BUILD_JOBS': '2'}), \
                mock.patch.object(build_compiler, 'free_memory', return_value=None), \
                mock.patch.object(p, 'doing', lambda d, part=None: (real_doing(d, part), seen.append((d, None if part is None else p.part)))):
            p.begin('ds1', str(out), ['compile', 'done'])
            p.step('compile')
            build_compiler.compile_gcc(str(out), [sys.executable, str(cc)], [], srcs, str(out / 'game.so.new'))
        parts = [part for _, part in seen if part is not None]
        self.assertEqual(parts, sorted(parts), 'the compile only goes forward')
        self.assertEqual(seen[-1], ('6 of 6 files done, linking', 1.0))
        self.assertTrue(any(d.startswith('2 of 6 files done') for d, _ in seen), seen)
        self.assertLess(parts[1], 1.0)


if __name__ == '__main__':
    unittest.main()
