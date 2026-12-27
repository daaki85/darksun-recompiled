#!/usr/bin/env python3
"""Scripted runs of the recompiled game, kept as regression tests.

Each test in tests/cases/*.toml names a script of keys and clicks on a
timeline, how long to run, and what must be true at the end: the screen must
have changed since a given second, a screenshot must be close to a reference
(tests/ref/<name>.png, written with --update), files the game must have
written must be there (`writes`, globs in the game folder: a new file, or
one from before the run written again, not one left as it was; `removes` names
the ones to delete afterwards, `keeps` the game's own files to put back as
they were, `changes` the ones that must come out rewritten: kept too, and a
pattern that matches no file fails), and the
log must not report misses, stack faults or unhandled calls. An `after`
screen check accepts a matching reference at any captured frame from that
checkpoint through the replay timeout.

    python3 tests/run.py             # every case
    python3 tests/run.py intro       # one
    python3 tests/run.py --update    # write the references from this run
    python3 tests/run.py -j 4        # four at a time (CI)
    python3 tests/run.py --part 2/3 --counts FILE   # the second of three parts (CI, a machine each), its cases listed in FILE
    python3 tests/run.py --total FILE FILE FILE     # those lists together: every case passed, each in exactly one part

Headless, so it runs in CI. The game's files are read from game/ds1 and the
program is build/cmake/dsun (or $DSUN). Every case runs in its own copy of
the game folders it uses (the games write their rosters and saves, and a
case removes the saves it made): the saves, rosters and anything else in
game/ are never touched, one at a time or side by side. The cases run in
real time (a case's `seconds` are the clock's), so the suite takes as long as
its cases added up: with -j N (or $DS_TEST_JOBS) N run side by side, the
longest first. A case with `after = "<case>"` runs after that one in the
same copy (save2-load loads what save1-write saved). The program must end
with exit code 0 (a case's `exit` names another); a name that is no case's is
an error. Needs Python 3.11 or later (tomllib) and Pillow (docs/BUILDING.md).
"""
import argparse
import concurrent.futures
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DSUN = os.environ.get('DSUN', os.path.join(ROOT, 'build', 'cmake', 'dsun'))
# A case with `game = "ds1o"` runs Shattered Lands with the Obsidian Edition mod (build/ds1o,
# tools/build_mod.sh): the mod's obsidian-edition folder is $DS_MOD, by default beside this repository.
def mod_rules(sequel=False):
    """The mod's rules as its Loader's defaults (or the settings beside it) set them: without
    them the helper's rule-gated code never runs. The sequel's helper takes those ported to it
    (ravager.RULES_PORTED), as the Loader masks them."""
    mask = ' & ravager.RULES_PORTED' if sequel else ''
    out = subprocess.run([sys.executable, '-c', 'from dsloader import game, launch, ravager; '
                          f'print("%08X" % (game.rules_from_settings(launch.load_settings()){mask}))'],
                         cwd=MOD, capture_output=True, text=True)
    return out.stdout.strip() or ('FF3FFBE5' if sequel else 'FF3FFFF5')


def creation_index(path):
    """The wide creation board's text, as the mod's Loader writes it for DS_WIDE_CREATION
    (dsloader/creationinfo.py): without it the board stays the stock one. A case asks for it with
    `creation_index = true`."""
    subprocess.run([sys.executable, '-c', 'import sys; from dsloader import creationinfo; creationinfo.write(sys.argv[1])',
                    path], cwd=MOD, check=True)


# Wake of the Ravager with the mod (`game = "ds2o"`, build/ds2o, tools/build_mod.sh ... ravager):
# its roster's and saves' character sheets are the Loader's (48h bytes, widened at each of its
# starts): the runner widens game/ds2's with the mod's own code and puts them back afterwards.
def mod_sheet_files(game_dir):
    out = subprocess.run([sys.executable, '-c', 'import sys; from dsloader import ravager; '
                          'print("\\n".join(ravager.sheet_files(sys.argv[1])))', game_dir],
                         cwd=MOD, capture_output=True, text=True)
    return [l for l in out.stdout.splitlines() if l.strip()]


def widen(game_dir):
    subprocess.run([sys.executable, '-c', 'import sys; from dsloader import ravager; ravager.widen_files(sys.argv[1])', game_dir],
                   cwd=MOD, check=True)


MOD = os.environ.get('DS_MOD', os.path.join(ROOT, '..', 'daaki85', 'darksun-obsidian-edition', 'obsidian-edition'))
# A case with `game = "ds2"` is Wake of the Ravager: the same program, its
# data folder and its CD; `game = "ct"` is the character transfer utility,
# run with both game folders (its files, for `writes` and `keeps`, are Wake
# of the Ravager's). `places` copies files into place first (a save to
# transfer), as {"game/ds1/SAVE01.SAV" = "tests/ref/arena.sav"}, and removes
# them afterwards.


def colours(path):
    from PIL import Image
    c = Image.open(path).getcolors(70000)
    return len(c) if c else 70000


def differs(a, b, tolerance):
    """Share of pixels that differ between two screenshots."""
    from PIL import Image, ImageChops
    ia, ib = Image.open(a).convert('RGB'), Image.open(b).convert('RGB')
    if ia.size != ib.size:
        return 1.0
    d = ImageChops.difference(ia, ib).convert('L').point(lambda v: 255 if v > 24 else 0)
    n = d.histogram()[255]
    return n / (ia.size[0] * ia.size[1])


def eventual_frame_problem(shots, ref, check, update):
    """Find a matching captured frame after the preceding checkpoint."""
    final = os.path.join(shots, 'final.bmp')
    frames = sorted(glob.glob(os.path.join(shots, 'shot_*.bmp')))
    start, end = check['after'], check.get('before', float('inf'))
    frames = [path for path in frames
              if start <= int(os.path.basename(path)[5:-4]) < end]
    if 'before' not in check and os.path.exists(final):
        frames.append(final)
    if update and frames:
        from PIL import Image
        Image.open(frames[-1]).save(ref)
        return None
    if not os.path.exists(ref):
        return f'no reference {ref} (run with --update)'
    best = 1.0
    for frame in frames:
        if colours(frame) < check.get('min_colours', 0):
            continue
        distance = differs(frame, ref, 24)
        if distance <= check.get('tolerance', 0.02):
            return None
        best = min(best, distance)
    return f'no frame after {check["after"]} s matched {os.path.basename(ref)} (best difference {best:.1%})'


def written(f):
    """What tells a file written again from one left as it was: its time and its bytes."""
    return os.stat(f).st_mtime_ns, open(f, 'rb').read()


def run_case(path, update, root=ROOT):
    """One case, with root the folder holding game/ (a copy of ROOT's: run_chain, so game/ is never touched)."""
    case = tomllib.load(open(path, 'rb'))
    name = os.path.splitext(os.path.basename(path))[0]
    shots = os.path.join(ROOT, 'build', 'tests', name)
    os.makedirs(shots, exist_ok=True)
    for f in glob.glob(os.path.join(shots, '*')):
        os.remove(f)
    cmd = [DSUN, '--headless', '--seconds', str(case['seconds']), '--shots', shots]
    game = case.get('game', 'ds1')
    game_dir = os.path.join(root, 'game', {'ct': 'ds2', 'ds1o': 'ds1', 'ds2o': 'ds2'}.get(game, game))
    kept = {}
    if game == 'ds2o':        # (the roster and saves as the mod's Loader leaves them: kept, widened, put back after)
        for f in mod_sheet_files(game_dir):
            kept[f] = open(f, 'rb').read()
        widen(game_dir)
    # the game rewrites these (its roster, CHARSAVE.GFF); the ones it must rewrite are kept too
    for pattern in case.get('keeps', []) + case.get('changes', []):
        for f in glob.glob(os.path.join(game_dir, pattern)):
            kept[f] = open(f, 'rb').read()
    placed = []
    for dst, src in case.get('places', {}).items():
        d = os.path.join(root, dst)
        open(d, 'wb').write(open(os.path.join(ROOT, src), 'rb').read())
        placed.append(d)
    there = {}                                    # what `writes` names that is there before the run: none the game wrote
    for pattern in case.get('writes', []):
        for f in glob.glob(os.path.join(game_dir, pattern)):
            there[f] = written(f)
    if game == 'ct':
        cmd += ['--transfer', '--ds1', 'game/ds1', '--ds2', 'game/ds2', '--build', 'build/ct']
    elif game == 'ds1o':                            # Shattered Lands with the Obsidian Edition mod
        cmd += ['--game', 'game/ds1', '--build', 'build/ds1o', '--mod', MOD]
    elif game == 'ds2o':                            # Wake of the Ravager with it, as the mod's Loader starts it
        cmd += ['--game', 'game/ds2', '--build', 'build/ds2o', '--cd', os.path.join(MOD, 'dos')]
    else:
        cmd += ['--game', f'game/{game}', '--build', f'build/{game}']
    if case.get('input'):
        cmd += ['--input', case['input']]
    env = dict(os.environ, DS_QUIET='', DS_WIDE='0', DS_CLOCK='1000000000')   # the clock pinned: the same dice every run
    if case.get('game') in ('ds1o', 'ds2o') and 'DS_RULES' not in env:    # the mod's rule switches, as its Loader sets them (runtime/main.c)
        env['DS_RULES'] = mod_rules(case.get('game') == 'ds2o')
    if case.get('creation_index'):
        env['DS_WIDE_CREATION'] = os.path.join(shots, 'creation.bin')
        creation_index(env['DS_WIDE_CREATION'])
    env.update(case.get('env', {}))                 # a case's own variables (DS_MT32_PORT, ...)
    problems = []
    try:
        result = subprocess.run(cmd, cwd=root, env=env, capture_output=True, text=True,
                                timeout=case['seconds'] + 60 + 150*case.get('input', '').count(':wait='))
        log = result.stderr
        if result.returncode != case.get('exit', 0):   # (an engine that failed after the checks were met)
            problems.append(f'the program exited with code {result.returncode}, wanted {case.get("exit", 0)}')
    except subprocess.TimeoutExpired as e:
        log = (e.stderr or b'').decode(errors='replace')
        problems.append(f'the replay process did not exit within {e.timeout} s')
    open(os.path.join(shots, 'log.txt'), 'w').write(log)
    for bad in ('no function at', '[sp]', 'unhandled', 'fatal:', 'is not code', 'Stack overflow', 'not the one this build was lifted from'):
        n = log.count(bad)
        if n and bad not in case.get('allow', []):
            problems.append(f'{n} x "{bad}" in the log')
    for text in case.get('log_has', []):           # lines the log must carry
        if text not in log:
            problems.append(f'the log lacks "{text}"')
    for text in case.get('log_lacks', []):         # lines it must not
        if text in log:
            problems.append(f'the log has "{text}"')
    for chk in case.get('screen', []):
        if 'after' in chk:
            ref = os.path.join(ROOT, 'tests', 'ref', f'{name}-{chk["ref"]}.png')
            problem = eventual_frame_problem(shots, ref, chk, update)
            if problem:
                problems.append(problem)
            continue
        at = chk['at']                            # a second, or "final": the screen the program ended on
        shot = os.path.join(shots, 'final.bmp' if at == 'final' else f'shot_{at:03d}.bmp')
        if not os.path.exists(shot):
            problems.append(f'no screenshot at {at} s')
            continue
        if 'min_colours' in chk and colours(shot) < chk['min_colours']:
            problems.append(f'{at} s: {colours(shot)} colours, wanted {chk["min_colours"]}')
        if 'ref' in chk:
            ref = os.path.join(ROOT, 'tests', 'ref', f'{name}-{chk["ref"]}.png')
            if update:
                from PIL import Image
                os.makedirs(os.path.dirname(ref), exist_ok=True)
                Image.open(shot).save(ref)
            elif not os.path.exists(ref):
                problems.append(f'no reference {ref} (run with --update)')
            else:
                d = differs(shot, ref, 24)
                if d > chk.get('tolerance', 0.02):
                    problems.append(f'{at} s: {d:.1%} of the screen differs from {os.path.basename(ref)}')
    if window := case.get('colour_window'):
        start, end = window['start'], window['end']
        counts = []
        for second in range(start, end + 1):
            frame = os.path.join(shots, f'shot_{second:03d}.bmp')
            if os.path.isfile(frame):
                counts.append(colours(frame))
            else:
                problems.append(f'no screenshot at {second} s')
        if counts and max(counts) < window['min_colours']:
            problems.append(f'{start}–{end} s: peak of {max(counts)} colours, wanted {window["min_colours"]}')
    for pattern in case.get('writes', []):        # (a new file, or one from before written again: not one left as it was)
        if not any(f not in there or written(f) != there[f] for f in glob.glob(os.path.join(game_dir, pattern))):
            problems.append(f'the game did not write {pattern}')
    for pattern in case.get('changes', []):       # kept files the program must have rewritten
        found = glob.glob(os.path.join(game_dir, pattern))
        if not found:                             # (nothing to compare: the check passed whatever the program did)
            problems.append(f'no {pattern} in the game folder: the program rewrote none')
        for f in found:
            if f in kept and open(f, 'rb').read() == kept[f]:
                problems.append(f'the program left {pattern} as it was')
    for pattern in case.get('removes', []):
        for f in glob.glob(os.path.join(game_dir, pattern)):
            os.remove(f)
    for f in placed:
        if os.path.exists(f):
            os.remove(f)
    for f, data in kept.items():
        open(f, 'wb').write(data)
    return name, problems


GAMES_OF = {'ds1': ['ds1'], 'ds1o': ['ds1'], 'ds2': ['ds2'], 'ds2o': ['ds2'], 'ct': ['ds1', 'ds2']}


def chains(cases):
    """The cases as runs of one or more: a case with `after` joins the run of the case it names."""
    meta = {c: tomllib.load(open(c, 'rb')) for c in cases}
    by_name = {os.path.splitext(os.path.basename(c))[0]: c for c in cases}
    runs = {c: [c] for c in cases}
    for c in cases:
        first = by_name.get(meta[c].get('after', ''))
        if first:
            while first not in runs:      # (the case it follows may follow another)
                first = next(k for k, v in runs.items() if first in v)
            runs[first] += runs.pop(c)
    return [(run, sum(meta[c]['seconds'] for c in run),
             sorted({g for c in run for g in GAMES_OF.get(meta[c].get('game', 'ds1'), ['ds1'])})) for run in runs.values()]


def run_chain(run, games, update):
    """A run of cases in its own copy of the game folders it uses; the rest of the repository
    (build/, tests/) linked in, read only."""
    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    root = tempfile.mkdtemp(prefix='dstest-', dir=os.path.join(ROOT, 'build'))
    try:
        for name in ('build', 'tests'):
            os.symlink(os.path.join(ROOT, name), os.path.join(root, name))
        for g in games:
            shutil.copytree(os.path.join(ROOT, 'game', g), os.path.join(root, 'game', g), symlinks=True)
        out = []
        for c in run:
            t = time.time()
            out.append(run_case(c, update, root) + (time.time() - t,))
        return out
    finally:
        shutil.rmtree(root, ignore_errors=True)


def unknown_names(names, cases):
    """The NAMES that are no case's (tests/cases/<name>.toml)."""
    known = {os.path.splitext(os.path.basename(c))[0] for c in cases}
    return [n for n in names if n not in known]


def part_of(cases, part, count):
    """The cases of part PART (from 1) of COUNT: whole runs of them (chains), the longest first, each to the part with
    the least to do, so the parts take about as long as each other. Every case is in exactly one part."""
    parts, load = [[] for _ in range(count)], [0] * count
    for run, seconds, _ in sorted(chains(cases), key=lambda r: (-r[1], r[0])):
        least = load.index(min(load))
        parts[least] += run
        load[least] += seconds
    return sorted(parts[part - 1])


def total(files, cases):
    """What is wrong with the parts' lists in FILES (--counts) taken together: a case no part ran, one that ran twice
    or did not pass, one that is none of CASES. Nothing wrong: an empty list."""
    names = {os.path.splitext(os.path.basename(c))[0] for c in cases}
    ran, problems = {}, []
    for f in files:
        with open(f, encoding='utf-8') as at:
            for name, passed in json.load(at).items():
                ran.setdefault(name, []).append(passed)
    problems += [f'{n}: no part ran it' for n in sorted(names - set(ran))]
    problems += [f'{n}: no such case here' for n in sorted(set(ran) - names)]
    problems += [f'{n}: ran in {len(p)} parts' for n, p in sorted(ran.items()) if len(p) > 1]
    problems += [f'{n}: failed' for n, p in sorted(ran.items()) if not all(p)]
    return problems


def run_cases(cases, jobs, update):
    """Every case in a copy of its games (run_chain), JOBS runs side by side: yields (name, problems, took)."""
    runs = sorted(chains(cases), key=lambda r: -r[1])          # the longest first
    with concurrent.futures.ThreadPoolExecutor(max(1, jobs)) as pool:
        for f in concurrent.futures.as_completed([pool.submit(run_chain, run, games, update) for run, _, games in runs]):
            yield from f.result()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('names', nargs='*')
    ap.add_argument('--update', action='store_true')
    ap.add_argument('-j', '--jobs', type=int, default=int(os.environ.get('DS_TEST_JOBS', '1')),
                    help='cases side by side, each in its own copy of the games (default 1, or $DS_TEST_JOBS)')
    ap.add_argument('--part', metavar='N/M', help='only the Nth of M parts of the cases')
    ap.add_argument('--counts', metavar='FILE', help='write the cases that ran, and whether each passed, to FILE')
    ap.add_argument('--total', nargs='+', metavar='FILE', help="check the parts' --counts files together; runs nothing")
    a = ap.parse_args()
    cases = sorted(glob.glob(os.path.join(ROOT, 'tests', 'cases', '*.toml')))
    if a.total:
        problems = total(a.total, cases)
        print('\n'.join(problems) or f'all {len(cases)} cases passed, each in one of {len(a.total)} parts')
        sys.exit(1 if problems else 0)
    if a.names:
        unknown = unknown_names(a.names, cases)
        if unknown:
            ap.error(f'no such case: {", ".join(unknown)} (tests/cases/*.toml)')
        cases = [c for c in cases if os.path.splitext(os.path.basename(c))[0] in a.names]
    if a.part:
        part, _, count = a.part.partition('/')
        if not (part.isdigit() and count.isdigit() and 1 <= int(part) <= int(count)):
            ap.error(f'--part {a.part}: a part and how many there are, as 2/3')
        cases = part_of(cases, int(part), int(count))
    failed, ran = 0, {}

    def report(name, problems, took=None):
        print(f'{"FAIL" if problems else "ok  "} {name}' + (f'  ({took:.0f} s)' if took is not None else ''), flush=True)
        for p in problems:
            print(f'       {p}', flush=True)
        return bool(problems)

    start = time.time()
    for name, problems, took in run_cases(cases, a.jobs, a.update):
        failed += report(name, problems, took)
        ran[name] = not problems
    if a.counts:
        with open(a.counts, 'w', encoding='utf-8') as out:
            json.dump(ran, out, indent=1, sort_keys=True)
    print(f'{len(cases)} cases, {max(1, a.jobs)} at a time: {time.time() - start:.0f} s')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
