#!/usr/bin/env python3
"""Build one game's module on the player's machine: from their own copy of the game to
build/<tag>/game.dll (game.so on Linux), which the program loads (runtime/dsmodule.h).

    python3 tools/build_game.py ds1  --game <Shattered Lands' folder>        --out build/ds1
    python3 tools/build_game.py ds2  --game <Wake of the Ravager's folder>   --out build/ds2
    python3 tools/build_game.py ct   --game <Wake of the Ravager's folder>   --out build/ct
    python3 tools/build_game.py ds1o --game <Shattered Lands' folder>        --out build/ds1o --mod-dos <mod>/dos
    python3 tools/build_game.py ds2o --game <Wake of the Ravager's folder>   --out build/ds2o --mod-dos <mod>/dos

The program runs it itself when a game's module is missing, or was made from another release of
the mod's helper (dsun --build-only makes it and stops; the mod's Loader does that before starting
the program). It does what tools/build_all.sh and tools/build_mod.sh do for one game (the image,
the entry-point lists the repository keeps in entries/, the function finder, the lifter, the
sound drivers), then compiles the translated code with the release's GCC (TinyCC if GCC fails),
or $CC. Nothing it makes leaves the machine: the module, the image and the
generated C stay in the output folder. Set DS_BUILD_TIMINGS=1 to also write timings.json for a
successful GCC build. Times are wall seconds. File times overlap across workers, and NASM runs
inside the image and helper steps.

A translation's DSUN_STRINGS.TXT beside the game's DSUN.EXE goes into every build of that game, the mod's
too (tools/game_strings.py), and the program builds again when the file changes.

The mod's builds (ds1o, ds2o) take the files the mod's Loader prepares in its dos folder
(DSUNLOG.EXE or DSUNLOG2.EXE, the helper, and its sources: the helper's routines are read from
them with nasm, which the release carries too) and the mod's dsloader beside that folder.
"""
import argparse
import errno
import hashlib
import json
import os
import shlex
import shutil
import sys
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))    # (the release's own Python doesn't put a script's folder there)
import build_compiler  # noqa: E402
import build_progress  # noqa: E402
from build_compiler import MB, compile_module, kill_on_exit, module_name, run_saying  # noqa: E402
from build_progress import BuildError, clock, log, say  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repository, or the release's builder folder
TOOLS = os.path.join(ROOT, 'tools')
FORMAT = 2           # built-from.txt's format: runtime/build.c's DS_BUILD_FORMAT, and build_image.py's
                     # LAYOUT_FORMAT (layout.json's layout_format, for a folder whose build stopped); it goes up when the
                     # image's layout moves (2: the game at 00A0h, not 0810h, 2026-12-01), and a build
                     # folder of another format has its lists and layout dropped (same_layout)
CODE = 6             # what the translated code does for the program that runs it: runtime/build.c's DS_BUILD_CODE
                     # (which says when it goes up). A build of another number is made again, its lists kept

GAMES = {            # tag: (the file it is made from, the game's command tail, the plain game's tag)
    'ds1': ('DSUN.EXE', '', None),
    'ds2': ('DSUN.EXE', '-W0 -L', None),
    'ct': ('CHARTRAN.EXE', '', None),
    'ds1o': ('DSUNLOG.EXE', '', 'ds1'),
    'ds2o': ('DSUNLOG2.EXE', '-W0 -L', 'ds2'),
}
HELPERS = {'ds1o': 'DSCLOG.EXE', 'ds2o': 'DSCLOG2.EXE'}
SIZES = {'ds1': 611408, 'ds2': 634416, 'ct': 24761}
STRINGS_FILE = 'DSUN_STRINGS.TXT'   # a translation's text for the game's program, beside its DSUN.EXE
                                    # (tools/game_strings.py; runtime/build.c builds again when it changes)


# A full disk in the words of Python, GCC and TinyCC on each system: a tool's own words are all there is.
DISK_FULL = ('No space left on device', 'There is not enough space on the disk', 'Disk quota exceeded')


def stop_reason(e, out):
    """Why the build stopped, for the player: the program shows it in its box (runtime/build.c's
    consume). A plain sentence for what a player can put right (a full disk, a file held or not
    theirs to write), else the error's own words. OUT: the build folder."""
    text = str(e)
    full = getattr(e, 'errno', None) in (errno.ENOSPC, getattr(errno, 'EDQUOT', None)) or any(w in text for w in DISK_FULL)
    if not full:                        # (TinyCC says only that it could not write)
        try:
            full = shutil.disk_usage(out).free < 8 * MB
        except OSError:
            pass
    if full:
        return 'The disk is full. Free some space (1 GB is plenty), then start the game again.'
    if isinstance(e, BuildError):
        return text
    if getattr(e, 'errno', None) == errno.EROFS:    # (an AppImage started as it is: its folder is mounted read-only)
        return (f'{out} is on a read-only disk, so the game can\'t be made there. Move the program to a '
                f'folder you can write in. An AppImage has to be unpacked first (PLAYING.md says how).')
    if isinstance(e, PermissionError):  # (Windows: also a game.dll that a running game has open)
        return (f'{e.filename or out} can\'t be changed. Close the game if it is running, and check that '
                f'you may write in that folder.')
    if isinstance(e, OSError):
        return f'{e.filename or out}: {e.strerror or text}.'
    return f'the builder itself failed ({type(e).__name__}: {text}).'


def find(folder, name, exact_wins=True):
    """folder/name in whatever case the folder has it; None when it has none. A case-sensitive file
    system can hold the name twice (DSUN.EXE and dsun.exe), and the one the folder listed first was
    taken: another on another machine. With EXACT_WINS the name as it is spelt here, as the game ships
    it, is taken first: so the program looks for its programs (runtime/main.c's exe_size_in, and
    runtime/build.c for the mod's DSCLOG.EXE and DSUNLOG.EXE). Otherwise the file must be the only one
    of its name: two stop the build. So do two of DSUN_STRINGS.TXT or RESOURCE.GFF whatever their
    spelling (EXACT_WINS false): the running program opens whichever its folder lists first
    (runtime/build.c's strings_changed, runtime/dos.c), and a build from the other one would not be the
    game that is played (a translation's other file: a build again at every start)."""
    if not folder or not os.path.isdir(folder):
        return None
    found = sorted(f for f in os.listdir(folder) if f.lower() == name.lower())
    if exact_wins and name in found:
        return os.path.join(folder, name)
    if len(found) > 1:
        raise BuildError(f'{folder} has {len(found)} files named {name}: {" and ".join(found)}. '
                         f'To the game these are the same name. Keep the game\'s own file and remove the other.')
    return os.path.join(folder, found[0]) if found else None


def run(args, step=None):
    """One of the tools, with this Python; its output goes to the log (the last lines shown)."""
    # (run through runpy with tools/ put on the path by hand: the release's embeddable Python
    # does not put a script's own folder on it, and the tools import each other. The release's own
    # Python runs with -E -s like the builder itself, so PYTHON* variables and user site cannot change it.)
    python = [sys.executable]
    if os.path.abspath(sys.executable).startswith(os.path.join(ROOT, 'python') + os.sep):
        python += ['-E', '-s']
    # (Its words in UTF-8, as run_saying reads them: in Windows' own encoding, a letter it has no place for,
    # in the game folder's name or a translation's line, stopped the tool as it printed.)
    cmd = python + ['-c', 'import runpy, sys; sys.path.insert(0, sys.argv[1]); sys.argv = sys.argv[2:]; '
           '[s.reconfigure(encoding="utf-8", errors="replace") for s in (sys.stdout, sys.stderr)]; '
           'runpy.run_path(sys.argv[0], run_name="__main__")', TOOLS, os.path.join(TOOLS, args[0])] + list(args[1:])
    env = dict(os.environ)
    nasm_dir = os.path.join(ROOT, 'nasm')
    if os.path.isdir(nasm_dir):
        env['PATH'] = nasm_dir + os.pathsep + env.get('PATH', '')
    start = time.perf_counter()
    p = run_saying(cmd, cwd=ROOT, env=env)
    if build_compiler.PROFILE is not None:
        stages = build_compiler.PROFILE['tools']
        stages[args[0]] = stages.get(args[0], 0) + (time.perf_counter() - start)
    out = p.stdout.strip()
    if out:
        log(out + '\n')
    if p.returncode != 0:
        lines = out.splitlines()
        if 'Traceback (most recent call last):' in lines:      # (its last line is the reason; the log has it all,
            lines = lines[-1:]                                 #  and the program's box had room for the rest alone)
        tail = '\n'.join(lines[-15:])
        raise BuildError(f'{args[0]} stopped (code {p.returncode}):\n{tail}')
    last = out.splitlines()[-1] if out else ''
    if step and last:
        say('      ' + last[:150])
    return out


def stamp_of(path):
    """'<size> <crc-32>': what runtime/main.c compares (crc32_file)."""
    data = open(path, 'rb').read()
    return f'{len(data)} {zlib.crc32(data) & 0xFFFFFFFF:08x}'


# ---- the entry-point lists (tools/entries.sh seed) ------------------------------------------------
def entries_name(tag, mod_dos):
    if tag in HELPERS:
        helper = find(mod_dos, HELPERS[tag])
        return f'{tag}-{hashlib.md5(open(helper, "rb").read()).hexdigest()[:8]}'
    return tag


def seed(out, name, mod_dos=None):
    """The repository's lists for this build merged into the build folder's: 'known'. For a mod
    build whose helper release has none (a release of the mod newer than this program), every
    earlier release's lists carried onto this helper (tools/entries_carry.py): 'carried'; with
    nothing to carry, 'missing'."""
    e = os.path.join(ROOT, 'entries', name)
    if not os.path.isdir(e):
        tag = name.split('-')[0]
        if mod_dos and tag in HELPERS:
            nasm_on_path()
            import entries_carry
            files = entries_carry.carry_files(os.path.join(ROOT, 'entries'), tag)
            if files:
                layout = json.load(open(os.path.join(out, 'layout.json')))
                try:
                    got, kept, lost = entries_carry.resolve(files, mod_dos, tag, layout)
                except SystemExit as why:           # (no nasm, or the helper's source not beside it)
                    say(f'      the earlier releases\' entry points were not carried: {why}')
                    got = None
                if got:
                    entries_carry.merge_into(out, got)
                    say(f'      {name} is newer than this release of Dark Sun Recompiled: {kept} entry points '
                        f'carried from {len(files)} earlier releases of the helper ({lost} no longer apply)')
                    return 'carried'
        say(f'      no saved entry points for {name}: that release of the Obsidian Edition is newer than this '
            f'Dark Sun Recompiled. The build may miss a part of the game, and the game stops if it reaches '
            f'that part. A newer Dark Sun Recompiled will know it.')
        return 'missing'
    for f in ('misses.txt', 'inside.txt'):
        src = os.path.join(e, f)
        if not os.path.exists(src):
            continue
        dst = os.path.join(out, f)
        lines = open(src).read().split('\n') + (open(dst).read().split('\n') if os.path.exists(dst) else [])
        seen, keep = set(), []
        for line in lines:
            w = line.split()
            if w and w[0] not in seen:
                seen.add(w[0]); keep.append(line)
        open(dst, 'w').write(''.join(x + '\n' for x in keep))
    return 'known'


# ---- the mod's builds: what tools/build_mod.sh does between the image and the finder -------------
def same_layout(d):
    """Whether the build folder D holds lists for this builder's layout: its built-from.txt of this
    FORMAT, or, without one (a build that stopped: the builder removes it first), its layout.json of
    this layout_format (tools/build_image.py's LAYOUT_FORMAT, absent before 2). A folder with
    neither (never built) has nothing old in it."""
    bf = os.path.join(d, 'built-from.txt')
    if os.path.exists(bf):
        return f'format={FORMAT}' in open(bf).read().splitlines()
    lay = os.path.join(d, 'layout.json')
    if os.path.exists(lay):
        try:
            return json.load(open(lay)).get('layout_format') == FORMAT
        except ValueError:
            return False
    return not any(os.path.exists(os.path.join(d, f)) for f in ('misses.txt', 'inside.txt'))


def drop_layout(d):
    """A build folder of another layout: its lists (the addresses a run found, in the old layout)
    and its image go, so nothing old is merged into the new build; the saved lists are seeded again."""
    for f in ('misses.txt', 'inside.txt', 'layout.json', 'image.bin', 'built-from.txt'):
        p = os.path.join(d, f)
        if os.path.exists(p):
            os.remove(p)


# ---- the build that was there --------------------------------------------------------------------------
# A build is made over the last one, which can be one the player still plays (Rebuild, or a build with the
# routines a run reached). One that failed or was stopped left neither: the old game.dll with no image and no
# built-from.txt, so nothing to play until a whole build worked, and a mod's build had lost the routines its
# runs had found. What the new build writes over is kept here until its module takes the old one's place.
KEPT = ('built-from.txt', 'image.bin', 'layout.json')
KEPT_LISTS = ('misses.txt', 'inside.txt')           # (copied: the build adds to them where they are)


def keep_build(out):
    if not all(os.path.exists(os.path.join(out, f)) for f in ('built-from.txt', module_name())):
        return
    kept = os.path.join(out, 'kept')
    os.makedirs(kept, exist_ok=True)
    for f in KEPT_LISTS:
        if os.path.exists(os.path.join(out, f)):
            shutil.copyfile(os.path.join(out, f), os.path.join(kept, f + '.new'))
            os.replace(os.path.join(kept, f + '.new'), os.path.join(kept, f))
    for f in KEPT:
        if os.path.exists(os.path.join(out, f)):
            os.replace(os.path.join(out, f), os.path.join(kept, f))


def put_back(out):
    """The build kept in OUT goes back where it was, if its module is still there (after a build that
    stopped, and before the next one when the last was killed)."""
    kept = os.path.join(out, 'kept')
    if not os.path.isdir(kept):
        return
    if os.path.exists(os.path.join(out, module_name())):
        for f in KEPT_LISTS + KEPT:
            if os.path.exists(os.path.join(kept, f)):
                os.replace(os.path.join(kept, f), os.path.join(out, f))
    shutil.rmtree(kept, ignore_errors=True)


def build_root(out):
    """The two mod slots share the plain game's entries and one lock per tag."""
    parent = os.path.dirname(os.path.abspath(out))
    return os.path.dirname(parent) if os.path.basename(parent) == 'previous' else parent


def plain_lists(out, tag, plain, game):
    """The plain game's build beside this one, for its lists and its layout: the player's own build
    of it when there is one, else its image alone (seeded with its lists), made here."""
    d = os.path.join(build_root(out), plain)
    if os.path.exists(os.path.join(d, 'layout.json')) and same_layout(d):
        return d
    d = os.path.join(os.path.dirname(out), f'.{plain}-for-{tag}')
    shutil.rmtree(d, ignore_errors=True)
    exe = find(game, 'DSUN.EXE')
    run(['build_image.py', exe, '--out', d] + (['--args', GAMES[plain][1]] if GAMES[plain][1] else []))
    seed(d, plain)
    return d


def overlay_floor(d):
    """The lowest address of a build's overlays that lies below the video memory (its layout.json); A0000h with none."""
    try:
        with open(os.path.join(d, 'layout.json')) as f:
            return min([0xA0000] + [x['seg'] * 16 for x in json.load(f)['modules'] if x['seg'] is not None])
    except (OSError, ValueError, KeyError):
        return 0xA0000


def mod_lists(out, plain_dir, last_floor=0xA0000):
    """build_mod.sh's two steps: the plain game's routines below the video memory merged in, and its
    overlays' entries moved to where the mod's build has each module.

    Overlays below the video memory move with the helper, so the last build's entries are kept only below
    the first of them, in this build and in the last (LAST_FLOOR). Kept past it, they fell inside other instructions:
    Shattered Lands built over 3.0.4's folder stopped at "unresolved reference to 'cpu_lar'" (2026-12-30)."""
    floor = min(last_floor, overlay_floor(out))
    m, i = os.path.join(out, 'misses.txt'), os.path.join(out, 'inside.txt')
    keep = set(x for x in open(m).read().split() if int(x, 16) < floor) if os.path.exists(m) else set()
    pm = os.path.join(plain_dir, 'misses.txt')
    if os.path.exists(pm):
        keep |= set(x for x in open(pm).read().split() if int(x, 16) < 0xA0000)
    open(m, 'w').write('\n'.join(sorted(keep, key=lambda x: int(x, 16))) + '\n')
    if os.path.exists(i):
        lines = [l for l in open(i).read().splitlines() if l.split() and int(l.split()[0], 16) < floor]
        open(i, 'w').write(''.join(l + '\n' for l in lines))
    if os.path.exists(pm) and os.path.exists(os.path.join(plain_dir, 'layout.json')):
        mods = {x['index']: x for x in json.load(open(os.path.join(plain_dir, 'layout.json')))['modules'] if x['seg'] is not None}
        ours = {x['index']: x for x in json.load(open(os.path.join(out, 'layout.json')))['modules'] if x['seg'] is not None}
        have = open(m).read().split()
        add = []
        for x in open(pm).read().split():
            a = int(x, 16)
            for k, mm in mods.items():
                if mm['seg'] * 16 <= a < mm['seg'] * 16 + mm['size'] and k in ours:
                    add.append(f"{a - mm['seg'] * 16 + ours[k]['seg'] * 16:05X}")
        open(m, 'a').write(''.join(x + '\n' for x in add if x not in have))


def nasm_on_path():
    """The release's NASM first on the PATH (the helper's source is assembled to read its labels)."""
    sys.path.insert(0, TOOLS)
    nasm_dir = os.path.join(ROOT, 'nasm')
    if os.path.isdir(nasm_dir) and nasm_dir not in os.environ.get('PATH', ''):
        os.environ['PATH'] = nasm_dir + os.pathsep + os.environ.get('PATH', '')


def helper_seeds(out, helper):
    """The helper's routines the finder can't follow to, from its source (build_mod.sh)."""
    nasm_on_path()
    import helper_symbols
    asm = os.path.join(os.path.dirname(helper), os.path.basename(helper).lower().replace('.exe', '.asm'))
    offs = helper_symbols.code_labels(asm, helper) if os.path.exists(asm) else None
    if offs is None:
        raise BuildError(f"the helper's routines were not read from {asm}: {helper_symbols.why_not_read(asm, helper)}")
    load = json.load(open(os.path.join(out, 'layout.json')))['tsr']['load']
    m = os.path.join(out, 'misses.txt')
    have = set(open(m).read().split())
    new = [f'{load * 16 + o:05X}' for o in offs]
    open(m, 'a').write(''.join(x + '\n' for x in new if x not in have))
    return len(offs)


# ---- one game -----------------------------------------------------------------------------------------
def build(tag, game, out, mod_dos=None, cc=None):
    if tag not in GAMES:
        raise BuildError(f'no game {tag}: one of {", ".join(GAMES)}')
    out = os.path.abspath(out)
    game = os.path.abspath(game) if game else game
    mod_dos = os.path.abspath(mod_dos) if mod_dos else mod_dos
    os.makedirs(out, exist_ok=True)
    if os.path.basename(os.path.normpath(out)) != tag:
        raise BuildError(f'the output folder must be named {tag} (the lifter names the build after it): {out}')
    put_back(out)
    try:
        return build_over(tag, game, out, mod_dos, cc)
    except BaseException:
        put_back(out)
        raise


def build_over(tag, game, out, mod_dos, cc):
    """build's work, over the build in OUT (absolute paths)."""
    exe_name, args, plain = GAMES[tag]
    # (misses.txt and inside.txt stay: what the game reached in play that the last build missed goes
    # into this one, as in a developer's rebuild; the mod's builds keep only their part below the
    # overlays, which a new helper does not move, mod_lists)
    # A rebuild for the same helper (a run found routines the last build missed: the program asks
    # for it) keeps the whole lists, the helper's part too: kept here, merged back after mod_lists.
    # A folder an older builder made (another layout) keeps nothing.
    if not same_layout(out):
        say(f'      {out} was made by an older builder: its lists are dropped and made again')
        drop_layout(out)
    same_helper = {}
    if plain and mod_dos:
        bf, h = os.path.join(out, 'built-from.txt'), find(mod_dos, HELPERS[tag])
        if h and os.path.exists(bf) and f'helper={stamp_of(h)}' in open(bf).read().splitlines():
            for f in ('misses', 'inside'):
                p = os.path.join(out, f + '.txt')
                if os.path.exists(p):
                    same_helper[f] = open(p).read().splitlines()
    last_floor = overlay_floor(out)
    keep_build(out)
    for stale in ('gen', 'functions.json', 'built-from.txt', 'timings.json'):
        p = os.path.join(out, stale)
        shutil.rmtree(p, ignore_errors=True) if os.path.isdir(p) else (os.path.exists(p) and os.remove(p))
    keys = (['read', 'plain', 'helper'] if plain else ['read']) + ['find', 'lift', 'drivers', 'compile', 'done']
    build_progress.PROGRESS.begin(tag, out, keys)
    t0 = time.perf_counter()

    def step(text):
        key = keys[build_progress.PROGRESS.index + 1]
        # (each step's line says when it began: the time since the build started)
        say(f'[{build_progress.PROGRESS.index + 2}/{len(keys)}] {text}' + (f'  ({clock(time.perf_counter() - t0)})' if key != 'read' else ''))
        build_progress.PROGRESS.step(key)

    if plain:
        if not mod_dos:
            raise BuildError(f'{tag} is the Obsidian Edition\'s build: give the mod\'s dos folder (--mod-dos)')
        src = find(mod_dos, exe_name)
        helper = find(mod_dos, HELPERS[tag])
        if not src or not helper:
            raise BuildError(f'{mod_dos} has no {exe_name} and {HELPERS[tag]}: start the mod once with its '
                             f'Loader, which prepares them')
        mod_root = os.path.dirname(os.path.abspath(mod_dos))
        if not os.path.exists(os.path.join(mod_root, 'dsloader', 'launch.py')):
            raise BuildError(f'{mod_root} is not the mod\'s obsidian-edition folder (no dsloader beside {mod_dos})')
        step('Reading the mod\'s game and its helper into memory')
        run(['build_image.py', src, '--out', out, '--args', args, '--tsr', helper, '--mod', mod_root], True)
        # The Loader can prepare a different selection while the compiler is running.
        with open(os.path.join(out, 'layout.json')) as f:
            layout = json.load(f)
        patched_stamp = layout['mod']['stamp']
        helper_stamp = layout['tsr']['stamp']
        step('The plain game\'s entry points, moved to the mod\'s places')
        mod_lists(out, plain_lists(out, tag, plain, game), last_floor)
        known = seed(out, entries_name(tag, mod_dos), mod_dos)
        if same_helper:
            import entries_carry
            entries_carry.merge_into(out, same_helper)
        step('The helper\'s own routines, from its source')
        say(f'      {helper_seeds(out, helper)} of the helper\'s routines seeded')
    else:
        src = find(game, exe_name)
        if not src:
            raise BuildError(f'{game} has no {exe_name}')
        if tag in SIZES and os.path.getsize(src) != SIZES[tag]:
            raise BuildError(f'{src} is {os.path.getsize(src)} bytes, but the GOG release\'s is {SIZES[tag]}. '
                             f'This builder knows only the GOG release')
        known = 'known'
        step('Reading the game\'s program into memory')
        if tag == 'ct':
            unpacked = os.path.join(out, 'CHARTRAN.EXE')
            run(['unlzexe.py', src, unpacked])
            run(['build_image.py', unpacked, '--out', out, '--original', src], True)
            os.remove(unpacked)
        else:
            run(['build_image.py', src, '--out', out] + (['--args', args] if args else []), True)
        known = seed(out, tag)
    step('Finding the game\'s routines')
    run(['find_funcs.py', out], True)
    strings = find(game, STRINGS_FILE, exact_wins=False) if tag != 'ct' else None
    strings_stamp = 'none'
    if strings:                                     # a translation's text (tools/game_strings.py: before the lifter)
        # (its stamp as the build reads it, not as it is after the compile: a translation saved meanwhile was
        # stamped as built, and the next start did not build it; with the old stamp the next start does)
        strings_stamp = stamp_of(strings)
        say(f'      the translation\'s text from {strings}')
        run(['game_strings.py', out, strings], True)
    step('Translating the routines to C')
    run(['lift.py', out], True)
    step('Translating the sound drivers')
    res = find(game, 'RESOURCE.GFF', exact_wins=False)
    if not res:
        raise BuildError(f'{game} has no RESOURCE.GFF')
    run(['lift_drivers.py', res, out], True)
    step('Compiling')
    target, used = compile_module(out, tag, cc)
    say(f'      {os.path.basename(target)}, {os.path.getsize(target) // 1024} KB ({used})')
    if plain and (stamp_of(src) != patched_stamp or stamp_of(helper) != helper_stamp):
        raise BuildError("The mod's Loader changed the game's files during this build. "
                         "Start the game again to build with the current settings.")
    source_stamp = patched_stamp if plain else stamp_of(src)
    stamp = os.path.join(out, 'built-from.txt')
    with open(stamp + '.new', 'w') as f:
        f.write(f'# Dark Sun Recompiled: what {os.path.basename(target)} here was made from, on this machine\n')
        f.write(f'format={FORMAT}\ncode={CODE}\ntag={tag}\nsource={source_stamp}\n')
        if plain:
            f.write(f'patched={patched_stamp}\nhelper={helper_stamp}\n')
            if layout['mod']['other_pace']:
                f.write(f"other_pace={layout['mod']['other_pace']}\n")
        f.write(f'strings={strings_stamp}\n')
        f.write(f'entries={known}\n')
        m = os.path.join(out, 'misses.txt')        # (a run that finds more has the program build it again)
        f.write(f'misses={len(open(m).read().split()) if os.path.exists(m) else 0}\n')
        f.write(f'built={time.strftime("%Y-%m-%d %H:%M:%S")}\n')
    os.replace(stamp + '.new', stamp)
    step('Done')
    return target


def profiled_build(args):
    import tempfile

    report = os.path.join(args.out, 'timings.json')
    with tempfile.TemporaryDirectory(dir=os.path.abspath(args.out)) as folder:
        nasm_times = os.path.join(folder, 'nasm.txt')
        open(nasm_times, 'w').close()
        previous = os.environ.get('DS_NASM_TIMES')
        os.environ['DS_NASM_TIMES'] = nasm_times
        build_compiler.PROFILE = dict(tag=args.tag, tools={}, files={})
        start = time.perf_counter()
        try:
            build(args.tag, args.game, args.out, args.mod_dos, args.cc)
            if 'compile' in build_compiler.PROFILE:
                with open(nasm_times) as f:
                    build_compiler.PROFILE.update(total=time.perf_counter() - start, nasm=sum(map(float, f)))
                with open(report, 'w') as f:
                    json.dump(build_compiler.PROFILE, f, indent=2)
                    f.write('\n')
        finally:
            build_compiler.PROFILE = None
            if previous is None:
                del os.environ['DS_NASM_TIMES']
            else:
                os.environ['DS_NASM_TIMES'] = previous


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('tag', choices=sorted(GAMES))
    ap.add_argument('--game', required=True, help="the game's folder (Wake of the Ravager's for ct and ds2o)")
    ap.add_argument('--out', required=True, help='the build folder, named after the tag (build/<tag> beside the program)')
    ap.add_argument('--mod-dos', help="the mod's dos folder, as its Loader prepares it (ds1o, ds2o)")
    ap.add_argument('--cc', help='the C compiler (default: $CC, a bundled compiler, or gcc, cc or tcc on PATH)')
    ap.add_argument("--progress-pipe", action="store_true", help=argparse.SUPPRESS)
    ap.add_argument('--no-pause', action='store_true', help='on a failure, do not wait for Enter')
    if argv is None and os.name != 'nt':
        argv = sys.argv[1:] + shlex.split(os.environ.get('DS_BUILD_ARGS', ''))
    a = ap.parse_args(argv)
    build_progress.PROGRESS.pipe = a.progress_pipe
    if hasattr(sys.stdout, 'reconfigure'):      # (a letter the console can't show is a ?, not the end of its lines)
        sys.stdout.reconfigure(errors='replace')
    try:
        return locked_build(a)
    except OSError as e:                        # (the build folder, its lock or its log could not be made)
        say(f'The build stopped: {stop_reason(e, a.out)}')
        return 1


def locked_build(a):
    os.makedirs(a.out, exist_ok=True)
    # Two Loader starts can select different patches for the same output folder.
    # The OS releases the lock even if the builder is interrupted.
    lock_dir = os.path.join(build_root(a.out), a.tag) if a.tag in HELPERS else a.out
    os.makedirs(lock_dir, exist_ok=True)
    with open(os.path.join(lock_dir, 'build.lock'), 'a+b') as lock:
        try:
            if os.name == 'nt':
                import msvcrt
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as e:
            # (closing the first build's window leaves it at work, so a second start comes here. The words
            # "The build stopped: " are what the program looks for: without them its box said only to read
            # the log, and that log is the other build's)
            if e.errno in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                say('The build stopped: this game is still being made by an earlier start. Let that one finish '
                    '(a few minutes), then start the game again.')
            else:
                say(f'The build stopped: {a.out} can\'t be locked for building ({e}).')
            return 1
        return build_with_log(a)


def front_window():
    """On Windows, bring this builder's own console window (its progress) to the front: started from
    the Obsidian Edition's Loader it opened behind the Loader's window (2026-12-05). A moment on top
    of every window, then back among the others, so it can still be covered by a click elsewhere."""
    if os.name != 'nt':
        return
    try:
        import ctypes
        from ctypes import wintypes
        user32, kernel32 = ctypes.windll.user32, ctypes.windll.kernel32
        kernel32.GetConsoleWindow.restype = wintypes.HWND      # (a pointer: not cut to an int)
        user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                        ctypes.c_int, ctypes.c_int, wintypes.UINT]
        user32.SetForegroundWindow.argtypes = [wintypes.HWND]
        hwnd = kernel32.GetConsoleWindow()
        if not hwnd:
            return
        SWP_NOMOVE, SWP_NOSIZE, SWP_SHOWWINDOW = 0x2, 0x1, 0x40
        for after in (-1, -2):                      # HWND_TOPMOST, then HWND_NOTOPMOST
            user32.SetWindowPos(hwnd, wintypes.HWND(after), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW)
        user32.SetForegroundWindow(hwnd)
    except Exception:                               # (only the window's place: never stop a build for it)
        pass


def stop_on_terminate():
    """SIGTERM (kill's own signal) and SIGHUP (the terminal closed) end the build as Ctrl+C does: through its
    cleanup (every compiler ended, kill_tree) and progress.json's "failed". By default Python died at once,
    leaving GCC and cc1 running and the progress file saying "running" (Codex, #225)."""
    if os.name == 'nt':
        return
    import signal

    def stop(signum, frame):
        raise SystemExit(128 + signum)
    for name in ('SIGTERM', 'SIGHUP'):
        try:
            signal.signal(getattr(signal, name), stop)
        except (AttributeError, ValueError, OSError):   # (not the main thread, or no such signal)
            pass


def build_with_log(a):
    front_window()
    kill_on_exit()
    stop_on_terminate()
    # (UTF-8, whatever the system's encoding: a tool's words can hold any letter, and one that Windows'
    # encoding has no place for ended the build with nothing said)
    build_progress.LOG = open(os.path.join(a.out, 'build.log'), 'w', encoding='utf-8', errors='replace')
    t0 = time.perf_counter()
    say(f'Dark Sun Recompiled: building {a.tag} from {a.game}' + (f' and {a.mod_dos}' if a.mod_dos else ''))
    say('Everything is made here, from your own copy of the game, and stays in ' + os.path.abspath(a.out))
    say('A first build takes a few minutes, once (up to a quarter of an hour on a slower PC). The line at the '
        'foot of this window shows how far it has got, and moves every second.')
    try:
        if os.environ.get('DS_BUILD_TIMINGS'):
            profiled_build(a)
        else:
            build(a.tag, a.game, a.out, a.mod_dos, a.cc)
    except Exception as e:
        build_progress.PROGRESS.finish('failed')
        if not isinstance(e, BuildError):
            import traceback
            log(traceback.format_exc())
        say(f'\nThe build stopped: {stop_reason(e, a.out)}\n(The whole log is {os.path.join(os.path.abspath(a.out), "build.log")}.)')
        if os.name == 'nt' and not a.no_pause and sys.stdin and sys.stdin.isatty():
            input('Press Enter to close this window.')
        return 1
    except BaseException:
        build_progress.PROGRESS.finish('failed')
        raise
    build_progress.PROGRESS.finish('done')
    total = int(time.perf_counter() - t0)
    say(f'Built in {clock(total)} ({total} seconds).')
    return 0


if __name__ == '__main__':
    sys.exit(main())
