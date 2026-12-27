"""tools/build_compiler.py's compile step (compile_gcc) with a stand-in compiler, no game files. On a PC
with 16 GB the builder started 16 GCC runs at once, filled the memory and seemed to stall at "56 of 65
compiled"; when it stopped, a compiler left running held the build folder (2026-12-15). Now the
compilers at once are capped by the free memory, a file that fails or runs too long beside others is
compiled again on its own, ten quiet seconds say how far it is and what is still compiling (Daaki:
"show at least some progress ... so people don't think they have stalled"), and every compiler is
ended when the build stops."""
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import build_compiler  # noqa: E402

# The stand-in compiler: what it does with a file is written in the file. "fail-once" fails the
# first time (a marker beside it remembers), "fail" always, "sleep N" takes N seconds; it notes its
# pid beside the file, and with -shared it makes the output (the link).
FAKE_CC = r'''
import os, sys, time
args = sys.argv[1:]
out = args[args.index('-o') + 1]
if '-shared' in args:
    open(out, 'w').write('linked'); sys.exit(0)
src = args[-1]
open(src + '.pid', 'w').write(str(os.getpid()))
words = open(src).read().split()
if 'sleep' in words:
    time.sleep(float(words[words.index('sleep') + 1]))
if 'fail-once' in words and not os.path.exists(src + '.failed'):
    open(src + '.failed', 'w').close(); print('cc1: out of memory allocating 65536 bytes'); sys.exit(1)
if 'fail' in words:
    print(src + ': error: something wrong'); sys.exit(1)
open(out, 'w').write('object')
'''


def alive(pid):
    try:
        os.kill(pid, 0)
    except OSError:
        return False
    return True


class Options(unittest.TestCase):
    def test_a_compiler_that_is_not_gcc_gets_none_of_gccs_own(self):
        """clang stops at an option of GCC's that it doesn't know: with CC=clang every file failed (0.3.1)."""
        knows = 'import sys; sys.exit(any(a.startswith("-fira") for a in sys.argv) and {})'
        for refuses, taken in (1, []), (0, build_compiler.FASTER):
            self.assertEqual(build_compiler.faster_of([sys.executable, '-c', knows.format(refuses)]), taken)
        self.assertEqual(build_compiler.faster_of(['no-such-compiler']), [])
        for name in filter(shutil.which, ('gcc', 'clang')):
            here = [name] + build_compiler.faster_of([name]) + ['-O1', '-E', '-x', 'c', os.devnull]
            self.assertEqual(subprocess.run(here, stdout=subprocess.DEVNULL).returncode, 0, name)


class Compile(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='buildcompile-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        cc = self.root / 'fakecc.py'
        cc.write_text(FAKE_CC)
        self.cmd = [sys.executable, str(cc)]
        self.out = self.root / 'ds1'
        self.out.mkdir()
        self.said = []
        for patch in (mock.patch.object(build_compiler, 'say', self.said.append),
                      mock.patch.dict(os.environ, {'DS_BUILD_JOBS': '4'}),
                      mock.patch.object(build_compiler, 'free_memory', return_value=None)):
            patch.start()
            self.addCleanup(patch.stop)

    def sources(self, **files):
        srcs = []
        for name, text in files.items():
            p = self.root / f'{name}.c'
            p.write_text(text)
            srcs.append(str(p))
        return srcs

    def compile(self, srcs):
        tmp = self.out / 'game.so.new'
        build_compiler.compile_gcc(str(self.out), self.cmd, [], srcs, str(tmp))
        return tmp

    def test_all_compile_and_link(self):
        tmp = self.compile(self.sources(**{f'recomp_{i:03}': 'ok' for i in range(10)}))
        self.assertEqual(tmp.read_text(), 'linked')
        self.assertIn('      10 of 10 compiled (100%', ' '.join(self.said))

    def test_a_file_that_fails_beside_others_is_compiled_again_alone(self):
        srcs = self.sources(recomp_000='fail-once sleep 0.3', recomp_001='sleep 0.6', recomp_002='ok', recomp_003='ok')
        tmp = self.compile(srcs)
        self.assertEqual(tmp.read_text(), 'linked')
        self.assertTrue(any('recomp_000.c (code 1), with others compiling' in s and 'on its own' in s for s in self.said),
                        self.said)

    def test_a_retry_alone_runs_with_nothing_beside_it(self):
        """More files than slots: once the retry starts, the files still waiting wait for it to end
        (Codex's review of PR #210)."""
        srcs = self.sources(recomp_000='fail-once sleep 0.3', recomp_001='sleep 0.6', recomp_002='ok', recomp_003='ok')
        live, overlap = [], []
        start = build_compiler.start_compile

        def watched(*a):
            r = start(*a)
            others = [x for x in live if x['process'].poll() is None]
            if any(x['src'] == srcs[0] and x.get('retry') for x in others) or \
                    (a[3] == srcs[0] and os.path.exists(srcs[0] + '.failed') and others):
                overlap.append(os.path.basename(a[3]))
            r['retry'] = a[3] == srcs[0] and os.path.exists(srcs[0] + '.failed')
            live.append(r)
            return r
        with mock.patch.dict(os.environ, {'DS_BUILD_JOBS': '2'}), mock.patch.object(build_compiler, 'start_compile', watched):
            tmp = self.compile(srcs)
        self.assertEqual(tmp.read_text(), 'linked')
        self.assertTrue(any('on its own' in s for s in self.said), self.said)
        self.assertEqual(overlap, [])

    def test_a_file_that_fails_alone_too_stops_the_build(self):
        srcs = self.sources(recomp_000='fail sleep 0.3', recomp_001='sleep 0.6', recomp_002='ok')
        with self.assertRaises(build_compiler.BuildError) as stopped:
            self.compile(srcs)
        self.assertIn('recomp_000.c', str(stopped.exception))
        self.assertIn('something wrong', str(stopped.exception))
        self.assertEqual(sum('on its own' in s for s in self.said), 1, self.said)

    def test_a_stopped_build_leaves_no_compiler_running(self):
        """Ctrl+C (or any error) while compilers run: each is ended, none holds the build folder."""
        srcs = self.sources(recomp_000='sleep 30', recomp_001='sleep 30', recomp_002='sleep 30')
        sleeps = [0]
        real_sleep = time.sleep

        def interrupted(seconds):
            sleeps[0] += 1
            if sleeps[0] == 5:
                raise KeyboardInterrupt
            real_sleep(seconds)
        t = time.perf_counter()
        with mock.patch.object(build_compiler.time, 'sleep', interrupted), self.assertRaises(KeyboardInterrupt):
            self.compile(srcs)
        self.assertLess(time.perf_counter() - t, 20)
        for s in srcs:
            pid_file = Path(s + '.pid')
            if os.name != 'nt' and pid_file.exists():
                self.assertFalse(alive(int(pid_file.read_text())), f'{s} left running')

    def test_a_file_failing_with_nothing_beside_it_is_not_tried_twice(self):
        with mock.patch.dict(os.environ, {'DS_BUILD_JOBS': '1'}), self.assertRaises(build_compiler.BuildError):
            self.compile(self.sources(recomp_000='fail-once'))
        self.assertFalse(any('on its own' in s for s in self.said), self.said)

    def test_a_compile_past_the_limit_beside_others_is_compiled_again_alone(self):
        srcs = self.sources(recomp_000='sleep 2', recomp_001='sleep 1.5')
        with mock.patch.object(build_compiler, 'COMPILE_LIMIT', 0.5):
            tmp = self.compile(srcs)
        self.assertEqual(tmp.read_text(), 'linked')        # (alone, it is never stopped for its time)
        self.assertTrue(any('took over' in s and 'compiled again on its own' in s for s in self.said), self.said)

    def test_a_quiet_spell_says_what_is_still_compiling(self):
        with mock.patch.object(build_compiler, 'QUIET_LIMIT', 0.5), \
                mock.patch.object(build_compiler, 'free_memory', return_value=3 << 30):
            self.compile(self.sources(recomp_000='sleep 1.5', recomp_001='ok'))
        line = [s for s in self.said if 'still compiling' in s]
        self.assertTrue(line, self.said)
        self.assertIn('recomp_000.c', line[0])
        self.assertIn('3.0 GB of memory free', line[0])

    def test_the_quiet_line_names_four_files_at_most(self):
        class Done:
            def poll(self):
                return 0
        running = [{'src': f'/x/recomp_{i:03}.c', 'started': 100 - i * 10, 'process': Done()} for i in range(6)]
        line = build_compiler.compiling_line(56, 65, 131, running, 200)
        self.assertIn('56 of 65 compiled (86%, 2 min 11 s)', line)
        self.assertIn('recomp_005.c (2 min 30 s), recomp_004.c (2 min 20 s)', line)
        self.assertIn('and 2 more', line)
        self.assertNotIn('recomp_000.c', line)

    def test_a_long_step_says_it_is_still_working(self):
        with mock.patch.object(build_compiler, 'QUIET_LIMIT', 0.4):
            p = build_compiler.run_saying([sys.executable, '-c', 'import time; time.sleep(1.1); print("done")'])
        self.assertEqual(p.returncode, 0)
        self.assertEqual(p.stdout.strip(), 'done')
        self.assertGreaterEqual(sum('still working' in s for s in self.said), 2, self.said)

    def test_little_free_memory_runs_fewer_at_once(self):
        srcs = self.sources(**{f'recomp_{i:03}': 'sleep 0.3' for i in range(6)})
        running, most = set(), [0]
        start = build_compiler.start_compile

        def counted(*a):
            r = start(*a)
            running.add(r['process'])
            most[0] = max(most[0], sum(p.poll() is None for p in running))
            return r
        # 150 MB free: 80% of it (120 MB) holds one 64 MB compile, not two.
        with mock.patch.object(build_compiler, 'free_memory', return_value=150 << 20), \
                mock.patch.object(build_compiler, 'start_compile', counted):
            self.compile(srcs)
        self.assertEqual(most[0], 1)

    def test_one_big_file_does_not_hold_the_small_ones_to_one_at_a_time(self):
        """The number at once was the count of the BIGGEST files that fit, kept to the end: a handheld with
        5 GB free compiled 67 files one after another (Daaki's ROG Ally, 2026-12-27)."""
        srcs = self.sources(recomp_000='sleep 0.6', **{f'recomp_{i:03}': 'sleep 0.6' for i in range(1, 9)})
        need = {src: (900 if src == srcs[0] else 100) << 20 for src in srcs}
        running, most = [], [0]
        start = build_compiler.start_compile

        def counted(*a):
            r = start(*a)
            running.append((r['process'], a[3]))
            now = [src for p, src in running if p.poll() is None]
            most[0] = max(most[0], len(now))
            self.assertLessEqual(sum(need[src] for src in now) >> 20, 1000 if len(now) > 1 else 900)
            return r
        # 1,250 MB free: 1,000 of it to use. The big file with one small one, then four small ones.
        with mock.patch.object(build_compiler, 'free_memory', return_value=1250 << 20), \
                mock.patch.object(build_compiler, 'compile_need', lambda src, faster: need[src]), \
                mock.patch.object(build_compiler, 'start_compile', counted):
            self.compile(srcs)
        self.assertEqual(most[0], 4)

    def test_the_need_of_a_file(self):
        big = self.root / 'drv_11.c'
        big.write_bytes(b' ' * (800 * 1024))
        self.assertEqual(build_compiler.compile_need(str(big)) >> 20, 623)
        self.assertEqual(build_compiler.compile_need(str(big), False), 800 << 20)       # (clang, say: none of FASTER)
        small = self.sources(recomp_000='ok')[0]
        self.assertEqual(build_compiler.compile_need(small), 64 << 20)
        self.assertEqual(build_compiler.compile_need(small, False), 256 << 20)


if __name__ == '__main__':
    unittest.main()
