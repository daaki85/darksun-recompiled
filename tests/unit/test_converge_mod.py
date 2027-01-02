"""tools/converge_mod.sh stops at a relift that fails (no game files: the program, cmake and the
tools are stand-ins made here; the script's own Python, which reads the runs' logs, is the real one).
A round's relift ran `find_funcs.py | sed`, `lift.py | grep | tail` and `cmake --build | grep` in a
shell of its own whose exit status nobody read: after a failed lift or compile the script said "round
N relifted", ran the program of the round before three more times, and ended with "NOT CONVERGING
... a fault, not a missing entry". Nor did anybody read the exit status of its set-up (the mod's folder,
the rule switches and the widened copy its Loader gives, the build's lists) or of its reading of a
round's logs: with any of them failed, no log had a miss in it, or an earlier convergence's count was
read again, and the script ended with CONVERGE_DONE. The runs' own exit statuses were lost too (started
with `&`, waited for all at once): a program that fell over at once, with no miss, was a clean run."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PYTHON3 = f"""#!/bin/sh
# python3 tools/X.py BUILD: a line of output, or the failure $FAIL_TOOL asks of that tool; the lifter
# leaves its mark in the build's gen folder. Anything else (-c, -: the script's own Python) is the real one's.
case "$1" in tools/*) ;; *) exec "{sys.executable}" "$@";; esac
echo "python3 $1" >> "$CALLS"
[ "$1" != "tools/$FAIL_TOOL" ] || {{ echo "$1: Traceback: boom"; exit 1; }}
[ "$1" != tools/lift.py ] || {{ mkdir -p "$2/gen"; : > "$2/gen/lifted"; }}
echo "$1: done"
"""
CMAKE = """#!/bin/sh
# cmake -S . -B DIR, and cmake --build DIR: the compile makes the program from what the lifter left
echo "cmake $1" >> "$CALLS"
[ "$1" = --build ] || [ -z "$FAIL_CONFIGURE" ] || { echo "CMake Error: boom" >&2; exit 1; }
[ "$1" = --build ] || exit 0
[ -z "$FAIL_COMPILE" ] || { echo "recomp_0.c:1: error: boom"; exit 1; }
for f in build/*/gen/lifted; do [ ! -f "$f" ] || : > "$2/built"; done
"""
DSUN = """#!/bin/sh
# the program: its arguments as runtime/main.c reads them (an option's value is the next word; a word
# that is no option ends it with exit status 2); it reaches a routine of the helper's the build lacks
# (and ends with $MISS_RC), until a relift and a compile have made it (then it ends with $BUILT_RC)
while [ $# -gt 0 ]; do
  case "$1" in
    --mod|--game|--cd|--build|--seconds|--input) [ $# -ge 2 ] || { echo "unknown argument $1" >&2; exit 2; }; shift 2 ;;
    --headless) shift ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
  esac
done
[ ! -f "$(dirname "$0")/built" ] || exit ${BUILT_RC:-0}
echo "12.5 [dispatch] no function at B1234 (ds=1F00 ss:sp=2000:FF00)" >&2
exit ${MISS_RC:-0}
"""
# The mod's Loader, as far as the script asks it: the rule switches, the sequel's share of them, and
# the sequel's roster and saves widened (here: a mark left in the folder).
LOADER = {
    '__init__.py': '',
    'launch.py': 'def load_settings(): return {}\n',
    'game.py': 'import os\n'
               'def rules_from_settings(settings):\n'
               '    if os.environ.get("FAIL_RULES"): raise KeyError("boom")\n'
               '    return 0xC0FFEE\n',
    'ravager.py': 'import os\n'
                  'if os.environ.get("FAIL_RULES"): raise ImportError("boom")\n'
                  'RULES_PORTED = 0x0F0F0F0F\n'
                  'def widen_files(folder):\n'
                  '    if os.environ.get("FAIL_WIDEN"): raise OSError("boom")\n'
                  '    open(os.path.join(folder, "WIDENED"), "w").close()\n'
                  '    return ["ROSTER.GFF"]\n',
}


@unittest.skipUnless(all(shutil.which(tool) for tool in ('flock', 'timeout', 'seq')), 'needs flock, timeout and seq')
class ConvergeMod(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='convergemod-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        for d in ('tools', 'bin', 'mod/dsloader', 'game/ds1', 'game/ds2', 'build/cmake', 'build/ds1o', 'build/ds2o'):
            (self.root / d).mkdir(parents=True)
        for name in ('converge_mod.sh', 'step.sh'):                     # (step.sh: its step and compile)
            shutil.copy(REPO / 'tools' / name, self.root / 'tools')
        for name, text in (('bin/python3', PYTHON3), ('bin/cmake', CMAKE), ('build/cmake/dsun', DSUN)):
            (self.root / name).write_text(text)
            (self.root / name).chmod(0o755)
        for name, text in LOADER.items():
            (self.root / 'mod/dsloader' / name).write_text(text)
        for game, build in (('ds1', 'ds1o'), ('ds2', 'ds2o')):
            for name, text in ((f'game/{game}/DUMMY.TXT', 'no game here\n'), (f'build/{build}/image.bin', ''),
                               (f'build/{build}/layout.json', '{"tsr": {}}\n'), (f'build/{build}/functions.json', '{}\n'),
                               (f'build/{build}/misses.txt', '0B000\n')):
                (self.root / name).write_text(text)

    def run_script(self, mod='mod', **env):
        """The script with the mod's folder MOD and ENV (a value of None: not set)."""
        mine = {k: v for k, v in os.environ.items() if k not in ('RAVAGER', 'DSUN', 'PENS_SAVE')}   # (the script reads them)
        env = {**mine, 'PATH': f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}", 'CALLS': str(self.root / 'calls.txt'),
               'DS_RULES': 'FF3FFFF5', 'ROUNDS': '6', **env}
        env = {k: v for k, v in env.items() if v is not None}
        out = subprocess.run(['sh', str(self.root / 'tools' / 'converge_mod.sh'), str(self.root / mod)],
                             capture_output=True, text=True, env=env, timeout=120)
        calls = self.root / 'calls.txt'
        return out, calls.read_text().splitlines() if calls.exists() else []

    def test_a_miss_is_kept_relifted_and_gone(self):
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("kept ['B1234']", out.stdout)
        self.assertIn('round 1 relifted', out.stdout)
        self.assertIn('clean after round 2', out.stdout)
        self.assertIn('CONVERGE_DONE', out.stdout)
        self.assertEqual((self.root / 'build/ds1o/misses.txt').read_text().split(), ['0B000', 'B1234'])
        self.assertEqual(calls, ['python3 tools/find_funcs.py', 'python3 tools/lift.py', 'cmake -S', 'cmake --build'])

    def test_a_failed_relift_stops_the_rounds(self):
        for tool in ('find_funcs.py', 'lift.py'):
            with self.subTest(tool=tool):
                self.setUp()                                            # (a tree of its own: no round has run in it)
                out, calls = self.run_script(FAIL_TOOL=tool)
                self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
                self.assertIn(f'tools/{tool}: Traceback: boom', out.stdout + out.stderr)
                what = tool + (' --every-switch' if tool == 'find_funcs.py' else '')
                self.assertIn(f'converge_mod.sh: "python3 tools/{what} build/ds1o" failed', out.stderr)
                self.assertNotIn('relifted', out.stdout)
                self.assertNotIn('NOT CONVERGING', out.stdout)          # (not the verdict of a fault in the helper)
                self.assertNotIn('CONVERGE_DONE', out.stdout)
                self.assertEqual(calls[-1], f'python3 tools/{tool}')    # (nothing ran after it: one round)
                self.assertEqual(calls.count('python3 tools/find_funcs.py'), 1)

    def test_a_failed_compile_stops_the_rounds(self):
        out, calls = self.run_script(FAIL_COMPILE='1')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('error: boom', out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: the compile failed', out.stderr)
        self.assertNotIn('relifted', out.stdout)
        self.assertNotIn('NOT CONVERGING', out.stdout)
        self.assertEqual(calls.count('cmake --build'), 1)

    def test_a_failed_configure_stops_the_rounds(self):
        out, calls = self.run_script(FAIL_CONFIGURE='1')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: cmake could not configure build/cmake', out.stderr)
        self.assertNotIn('relifted', out.stdout)
        self.assertEqual(calls[-1], 'cmake -S')

    def test_no_program_is_not_converged(self):
        """With no program to run (not built yet, a wrong $DSUN) no run's log has a miss in it: that
        counted as a clean round, and the script ended with CONVERGE_DONE and exit status 0."""
        (self.root / 'build/cmake/dsun').unlink()
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('converge_mod.sh: no program build/cmake/dsun', out.stderr)
        self.assertNotIn('clean after round', out.stdout)
        self.assertNotIn('CONVERGE_DONE', out.stdout)

    def test_a_program_that_falls_over_with_no_miss_is_not_a_clean_round(self):
        """A relift that makes a program which ends at once (here: exit status 139, as after a fault at
        its start): no log of round 2 had a miss in it, and that was "clean after round 2" and
        CONVERGE_DONE, the lists ready to be saved."""
        out, calls = self.run_script(BUILT_RC='139')
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn('round 1 relifted', out.stdout)
        self.assertIn('recall: 0 miss(es), kept [], 0 overflows, first at -, exit 139', out.stdout)
        self.assertIn('converge_mod.sh: no miss in round 2, and these runs did not end well: '
                      'recall (exit 139), arena (exit 139), done (exit 139), spread (exit 139)', out.stderr)
        self.assertNotIn('clean after round', out.stdout)
        self.assertNotIn('CONVERGE_DONE', out.stdout)
        self.assertEqual(calls.count('python3 tools/lift.py'), 1)       # (and no relift for what is no missing entry)

    def test_a_run_that_fell_over_at_its_miss_is_relifted(self):
        """A miss may take the run down with it: the round is judged by its misses, as before."""
        out, calls = self.run_script(MISS_RC='139')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("recall: 1 miss(es), kept ['B1234'], 0 overflows, first at 12.5, exit 139", out.stdout)
        self.assertIn('round 1 relifted', out.stdout)
        self.assertIn('clean after round 2', out.stdout)
        self.assertIn('CONVERGE_DONE', out.stdout)

    def stopped_before_a_run(self, out, words):
        """The script's end when it cannot set a round up: exit status 1, WORDS, and no run made."""
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn(words, out.stderr)
        self.assertNotIn('CONVERGE_DONE', out.stdout)
        self.assertEqual(list(self.root.glob('build/converge*/*.log')), [], out.stdout + out.stderr)

    def test_no_mod_folder_is_not_converged(self):
        """A folder that is not there (a mistyped path, the default one on another machine): cd failed,
        the program got `--mod --game ...` and ended on its arguments in every run, no log had a miss
        in it, and the script ended with "clean after round 1", CONVERGE_DONE and exit status 0."""
        out, calls = self.run_script(mod='no-such-mod', DS_RULES=None)
        self.stopped_before_a_run(out, f"converge_mod.sh: no mod folder {self.root / 'no-such-mod'}")

    def test_rules_the_loader_cannot_give_stop_it(self):
        """Without the rule switches the helper's rule-gated code never runs, and no run finds its
        entries (the script's own words): rounds without them were clean rounds all the same."""
        for env in ({'DS_RULES': None}, {'RAVAGER': '1'}):                # (its own, and the sequel's share of those given)
            with self.subTest(env=env):
                self.setUp()
                out, calls = self.run_script(FAIL_RULES='1', **env)
                self.stopped_before_a_run(out, "converge_mod.sh: the mod's rule switches could not be read")
                self.assertNotIn('rules', out.stdout)

    def test_the_rules_are_the_loaders_when_none_are_given(self):
        out, calls = self.run_script(DS_RULES=None)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('rules 00C0FFEE\n', out.stdout)
        self.assertIn('CONVERGE_DONE', out.stdout)

    def test_a_build_with_a_list_missing_stops_it(self):
        """The mod's build not made, or not whole: each run's copy of it lacked the file, and a
        program that cannot start has no miss in its log either."""
        for name in ('image.bin', 'layout.json', 'functions.json', 'misses.txt'):
            with self.subTest(name=name):
                self.setUp()
                (self.root / 'build/ds1o' / name).unlink()
                out, calls = self.run_script()
                self.stopped_before_a_run(out, f'converge_mod.sh: no build/ds1o/{name}')

    def test_logs_that_cannot_be_read_are_not_a_clean_round(self):
        """The reading of a round's logs fails (here: the layout names no end the reader can use) in a
        folder an earlier convergence left its count in: that count, 0, was read again, and the script
        ended with "clean after round 1" and CONVERGE_DONE."""
        (self.root / 'build/converge').mkdir()
        for name in ('newcount', 'newkept'):
            (self.root / 'build/converge' / name).write_text('0')
        (self.root / 'build/ds1o/layout.json').write_text('{"tsr": {"end": "the end"}}\n')
        out, calls = self.run_script()
        self.assertEqual(out.returncode, 1, out.stdout + out.stderr)
        self.assertIn("converge_mod.sh: round 1's logs could not be read", out.stderr)
        self.assertNotIn('clean after round', out.stdout)
        self.assertNotIn('CONVERGE_DONE', out.stdout)
        self.assertEqual(calls, [])                                     # (and no relift on what was not read)

    def test_the_sequels_rounds_run_on_the_loaders_widened_copy(self):
        out, calls = self.run_script(RAVAGER='1')
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn('rules 0F0F0F05\n', out.stdout)                   # (FF3FFFF5, the sequel's share of it)
        self.assertIn("widened: ['ROSTER.GFF']", out.stdout)
        self.assertIn("start: 1 miss(es), kept ['B1234']", out.stdout)
        self.assertIn('clean after round 2', out.stdout)
        self.assertIn('CONVERGE_DONE', out.stdout)
        for run in ('master', 'g_start', 'g_create', 'g_load'):
            self.assertEqual(sorted(p.name for p in (self.root / 'build/converge2' / run).iterdir()), ['DUMMY.TXT', 'WIDENED'])
        self.assertEqual(calls, ['python3 tools/find_funcs.py', 'python3 tools/lift.py', 'cmake -S', 'cmake --build'])

    def test_a_copy_the_loader_cannot_widen_stops_the_sequels_rounds(self):
        """The copy stayed as the game ships it, the rounds ran on it, and every later convergence
        took it for the widened one (it is made once): now it is removed, to be made again."""
        out, calls = self.run_script(RAVAGER='1', FAIL_WIDEN='1')
        self.stopped_before_a_run(out, "converge_mod.sh: the mod's Loader could not widen")
        self.assertFalse((self.root / 'build/converge2/master').exists())


if __name__ == '__main__':
    unittest.main()
