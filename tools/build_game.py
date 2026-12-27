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
import re
import shlex
import shutil
import subprocess
import sys
import time
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repository, or the release's builder folder
TOOLS = os.path.join(ROOT, 'tools')
FORMAT = 2           # built-from.txt's format: runtime/build.c's DS_BUILD_FORMAT, and build_image.py's
                     # LAYOUT_FORMAT (layout.json's layout_format, for a folder whose build stopped); it goes up when the
                     # image's layout moves (2: the game at 00A0h, not 0810h, 2026-12-01), and a build
                     # folder of another format has its lists and layout dropped (same_layout)
CODE = 1             # what the translated code does for the program that runs it: runtime/build.c's DS_BUILD_CODE
                     # (which says when it goes up). A build of another number is made again, its lists kept

GAMES = {            # tag: (the file it is made from, the game's command tail, the plain game's tag)
    'ds1': ('DSUN.EXE', '', None),
    'ds2': ('DSUN.EXE', '-W0 -L', None),
    'ct': ('CHARTRAN.EXE', '', None),
    'ds1o': ('DSUNLOG.EXE', '', 'ds1'),
    'ds2o': ('DSUNLOG2.EXE', '-W0 -L', 'ds2'),
}
HELPERS = {'ds1o': 'DSCLOG.EXE', 'ds2o': 'DSCLOG2.EXE'}
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)      # (the compiler's runs: no console of their own on Windows)
SIZES = {'ds1': 611408, 'ds2': 634416, 'ct': 24761}
STRINGS_FILE = 'DSUN_STRINGS.TXT'   # a translation's text for the game's program, beside its DSUN.EXE
                                    # (tools/game_strings.py; runtime/build.c builds again when it changes)


class BuildError(Exception):
    pass


LOG = None
# Optional developer profile. Child Python tools append NASM time to a side file.
PROFILE = None


def say(text):
    PROGRESS.clear_line()
    try:
        print(text, flush=True)
    except (OSError, ValueError):            # (no console to write to: the log has it all)
        sys.stdout = open(os.devnull, 'w')
    log(text + '\n')
    PROGRESS.said()


def log(text):
    """TEXT into build.log. A log that can't be written (the disk full) is not what stops a build:
    the step that needs the space says so."""
    if LOG:
        try:
            LOG.write(text); LOG.flush()
        except OSError:
            pass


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
        return (f'{out} is on a read-only disk, and the game is made beside this program. Move the program to a '
                f'folder you can write in; an AppImage has to be unpacked first (PLAYING.md says how).')
    if isinstance(e, PermissionError):  # (Windows: also a game.dll that a running game has open)
        return (f'{e.filename or out} can\'t be changed. Close the game if it is running, and check that '
                f'you may write in that folder.')
    if isinstance(e, OSError):
        return f'{e.filename or out}: {e.strerror or text}.'
    return f'the builder itself failed ({type(e).__name__}: {text}).'


# ---- how far the build has got --------------------------------------------------------------------------
# A first start's build takes minutes (3 to 15 on players' PCs), and a build that printed nothing for
# 9 minutes at "56 of 65 compiled" looked stalled (Daaki, 2026-12-15). So the build shows, every second:
# a line kept at the window's foot (a spinner, how far in all, the step, what it is doing, the time so
# far and a rough time left), the same in the window's title (seen in the taskbar), and progress.json in
# the build folder, which the mod's Loader reads to say the game is being built (its status line). A
# line goes into the window's scroll-back too after QUIET_LIMIT seconds with none (run_saying, compile_gcc).

# Each step's share of a build's time, measured on a GCC build (2026-12-15, Linux, 4 cores): the
# compile is nine tenths of it (drv_11.c alone 35 s). A rebuild on the same PC uses that PC's own times (step-times.json).
STEP_SHARE = {'read': 2, 'plain': 2, 'helper': 2, 'find': 3, 'lift': 3, 'drivers': 1, 'compile': 87, 'done': 0}
GAME_NAMES = {'ds1': 'Shattered Lands', 'ds2': 'Wake of the Ravager', 'ct': 'the character transfer',
              'ds1o': 'Shattered Lands (Obsidian Edition)', 'ds2o': 'Wake of the Ravager (Obsidian Edition)'}
SPINNER = '|/-\\'
DEFAULT_TOTAL = 300       # seconds a first build is taken to need before this PC has built once


def clock(seconds):
    """0:42, 12:05, 1:02:03."""
    seconds = int(max(0, seconds))
    h, m, s = seconds // 3600, seconds // 60 % 60, seconds % 60
    return f'{h}:{m:02}:{s:02}' if h else f'{m}:{s:02}'


def about(seconds):
    """A rough time: 'under a minute', 'about 4 minutes'."""
    if seconds < 50:
        return 'under a minute'
    minutes = max(1, round(seconds / 60))
    return f'about {minutes} minute{"s" if minutes > 1 else ""}'


class Progress:
    """How far the build has got, shown as it goes (see above). Every call is cheap and never stops a
    build: the console, the title and the file are only for the player's eyes."""

    def __init__(self):
        self.out = self.tag = None
        self.keys = []
        self.share = dict(STEP_SHARE)
        self.t0 = time.perf_counter()
        self.index = -1
        self.step_t0 = self.t0
        self.part = 0.0                      # how far through the step, 0 to 1
        self.detail = ''
        self.times = {}
        self.drawn = 0                       # the live line's width on screen (0: none)
        self.last_draw = self.last_file = 0.0
        self.last_said = self.t0
        self.turn = 0
        self.state = 'running'
        self.counted = False
        self._times_cache = None
        self.pipe = False
        try:
            self.live = bool(sys.stdout) and sys.stdout.isatty() and not os.environ.get('DS_BUILD_PLAIN')
        except (OSError, ValueError, AttributeError):
            self.live = False

    def begin(self, tag, out, keys):
        self.tag, self.out, self.keys = tag, out, keys
        self.t0 = self.step_t0 = self.last_said = time.perf_counter()
        self.index, self.state = -1, 'running'
        mine = self._load_times().get(tag)
        if isinstance(mine, dict) and all(isinstance(mine.get(k), (int, float)) for k in keys if k != 'done'):
            self.share = {k: max(0.5, float(mine.get(k, 0))) for k in keys}     # (this PC's own times)

    def step(self, key, detail=''):
        now = time.perf_counter()
        if 0 <= self.index < len(self.keys):
            self.times[self.keys[self.index]] = round(now - self.step_t0, 1)
        self.index = self.keys.index(key) if key in self.keys else self.index + 1
        self.step_t0, self.part, self.detail, self.counted = now, 0.0, detail, False
        self._times_cache = None
        self.tick(force=True)

    def doing(self, detail, part=None):
        """What the step is doing now; PART, how far through it, when it can tell (never back: an
        estimate that grows as a big file runs long holds still rather than going back)."""
        self.detail = detail
        if part is not None:
            self.part, self.counted = max(self.part if self.counted else 0.0, min(1.0, part)), True
        self.tick()

    def fraction(self):
        """How far in all, 0 to 1: the steps done by their shares, and this one's part of its share
        (a count where the step has one, the compile's; else its time against what it should take,
        never past 90% of it)."""
        if not self.keys or self.index < 0:
            return 0.0
        shares = [self.share.get(k, 1) for k in self.keys]
        total = sum(shares) or 1
        here = shares[self.index]
        part = self.part
        if not self.counted:
            expected = here / total * (self.expected_total() or DEFAULT_TOTAL)
            part = min(0.9, (time.perf_counter() - self.step_t0) / max(1.0, expected) * 0.9)
        return min(1.0, (sum(shares[:self.index]) + here * part) / total)

    def expected_total(self):
        """The whole build's seconds on this PC the last time, else None."""
        mine = self._load_times().get(self.tag) if self.out else None
        try:
            return sum(float(v) for v in mine.values()) if isinstance(mine, dict) else None
        except (TypeError, ValueError):
            return None

    def left(self, elapsed, frac):
        """Rough seconds left, or None while it is too early to say."""
        if frac < 0.12 or elapsed < 20:
            return None
        return elapsed * (1 - frac) / frac

    def line(self, now=None):
        now = now or time.perf_counter()
        elapsed = now - self.t0
        frac = self.fraction()
        n = self.index + 1
        name = STEP_NAMES.get(self.keys[self.index], '') if 0 <= self.index < len(self.keys) else ''
        left = self.left(elapsed, frac)
        bits = [f'{int(frac * 100)}%', f'step {n} of {len(self.keys)}: {name}' if name else '']
        if self.detail:
            bits.append(self.detail)
        bits.append(f'{clock(elapsed)} so far')
        if left is not None:
            bits.append(f'{about(left)} left')
        return [b for b in bits if b], frac, elapsed, left

    def tick(self, force=False):
        """Redraw the live line and the title (each second at most) and write progress.json (each
        two seconds). (The scroll-back's lines for a quiet spell are run_saying's and compile_gcc's.)"""
        if self.index < 0:
            return
        now = time.perf_counter()
        if not force and now - self.last_draw < 1.0:
            return
        self.last_draw = now
        try:
            bits, frac, elapsed, left = self.line(now)
            self.turn += 1
            if self.pipe:
                print(" | ".join(bits), flush=True)
            if self.live:
                self._draw(SPINNER[self.turn % 4] + ' ' + ' | '.join(bits))
            set_title(f'{int(frac * 100)}% Building {GAME_NAMES.get(self.tag, self.tag)}: '
                      f'step {self.index + 1} of {len(self.keys)}, {clock(elapsed)}')
            if force or now - self.last_file >= 2.0:
                self.last_file = now
                self._write(frac, elapsed, left)
        except Exception:
            pass

    def summary(self):
        """How far in all and the time left, for a line in the scroll-back ('' before the first step)."""
        if self.index < 0 or self.state != 'running':
            return ''
        bits, _, _, _ = self.line()
        return ', '.join([bits[0] + ' in all'] + [b for b in bits[1:] if 'left' in b])

    def _draw(self, text):
        try:
            width = shutil.get_terminal_size((80, 24)).columns - 1
            text = text[:max(20, width)]
            pad = max(0, self.drawn - len(text))
            sys.stdout.write('\r' + text + ' ' * pad + '\b' * pad)
            sys.stdout.flush()
            self.drawn = len(text)
        except (OSError, ValueError):
            self.live = False

    def clear_line(self):
        if self.drawn:
            try:
                sys.stdout.write('\r' + ' ' * self.drawn + '\r')
                sys.stdout.flush()
            except (OSError, ValueError):
                self.live = False
            self.drawn = 0

    def said(self):
        self.last_said = time.perf_counter()
        if self.live and self.index >= 0 and self.state == 'running':
            self.last_draw = 0.0
            self.tick()

    def finish(self, state):
        """The build ended (done or failed): the file says so, the live line goes, and a finished
        build's step times are kept for the next estimate on this PC."""
        now = time.perf_counter()
        if 0 <= self.index < len(self.keys) and self.keys[self.index] not in self.times:
            self.times[self.keys[self.index]] = round(now - self.step_t0, 1)
        self.state = state
        self.clear_line()
        if self.out is None:
            return
        try:
            self._write(1.0 if state == 'done' else self.fraction(), now - self.t0, 0 if state == 'done' else None)
            if state == 'done' and self.times:
                times = self._load_times()
                times[self.tag] = self.times
                path = self._times_path()
                with open(path + '.new', 'w') as f:
                    json.dump(times, f, indent=1)
                os.replace(path + '.new', path)
                self._times_cache = None
        except Exception:
            pass
        set_title(('Built ' if state == 'done' else 'Build stopped: ') + GAME_NAMES.get(self.tag, self.tag))

    def _times_path(self):
        return os.path.join(os.path.dirname(os.path.abspath(self.out)), 'step-times.json')

    def _load_times(self):
        if self._times_cache is not None:
            return dict(self._times_cache)
        self._times_cache = self._read_times()
        return dict(self._times_cache)

    def _read_times(self):
        try:
            with open(self._times_path()) as f:
                got = json.load(f)
            return got if isinstance(got, dict) else {}
        except (OSError, ValueError, TypeError):
            return {}

    def _write(self, frac, elapsed, left):
        """progress.json in the build folder, for the mod's Loader (dsloader viewer's status line)."""
        if not self.out:
            return
        n = self.index + 1
        info = {'tag': self.tag, 'game': GAME_NAMES.get(self.tag, self.tag), 'state': self.state,
                'percent': int(frac * 100), 'step': n, 'steps': len(self.keys),
                'step_name': STEP_NAMES.get(self.keys[self.index], '') if 0 <= self.index < len(self.keys) else '',
                'detail': self.detail, 'elapsed': int(elapsed), 'left': None if left is None else int(left),
                'pid': os.getpid(), 'updated': time.time()}
        path = os.path.join(self.out, 'progress.json')
        try:
            with open(path + '.new', 'w') as f:
                json.dump(info, f)
            os.replace(path + '.new', path)
        except OSError:                      # (the Loader reading it just then, on Windows: next time)
            pass


STEP_NAMES = {'read': "reading the game's program", 'plain': "the plain game's entry points",
              'helper': "the helper's routines", 'find': "finding the game's routines",
              'lift': 'translating them to C', 'drivers': 'translating the sound drivers',
              'compile': 'compiling', 'done': 'done'}


def set_title(text):
    """The build window's title (seen in the taskbar while it is behind others)."""
    try:
        if os.name == 'nt':
            import ctypes
            ctypes.windll.kernel32.SetConsoleTitleW(text)
        elif PROGRESS.live:
            sys.stdout.write('\x1b]0;' + text.replace('\x07', '') + '\x07')
            sys.stdout.flush()
    except Exception:
        pass


PROGRESS = Progress()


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
        raise BuildError(f'{folder} has {len(found)} files named {name}: {" and ".join(found)} (one name to DOS, '
                         f'whatever the case). Keep the game\'s own and remove the other.')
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
    if PROFILE is not None:
        stages = PROFILE['tools']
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
        say(f'      no saved entry points for {name}: this release of Dark Sun Recompiled predates that '
            f'release of the Obsidian Edition, and the game may stop where it reaches a routine the '
            f'build missed (a newer Dark Sun Recompiled knows it)')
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


def module_name():
    return 'game.dll' if os.name == 'nt' else 'game.so'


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


def mod_lists(out, plain_dir):
    """build_mod.sh's two steps: the plain game's routines below the video memory merged in, and its
    overlays' entries moved to where the mod's build has each module."""
    m, i = os.path.join(out, 'misses.txt'), os.path.join(out, 'inside.txt')
    keep = set(x for x in open(m).read().split() if int(x, 16) < 0xA0000) if os.path.exists(m) else set()
    pm = os.path.join(plain_dir, 'misses.txt')
    if os.path.exists(pm):
        keep |= set(x for x in open(pm).read().split() if int(x, 16) < 0xA0000)
    open(m, 'w').write('\n'.join(sorted(keep, key=lambda x: int(x, 16))) + '\n')
    if os.path.exists(i):
        lines = [l for l in open(i).read().splitlines() if l.split() and int(l.split()[0], 16) < 0xA0000]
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


# ---- the compiler -----------------------------------------------------------------------------------
def runnable(p):
    """A compiler path: present, and executable here (Windows only checks that it exists)."""
    return os.path.exists(p) and (os.name == 'nt' or os.access(p, os.X_OK))


def compiler(want=None):
    """[command, kind]: --cc, else $CC, else the release's GCC (builder/gcc), else its TinyCC
    (builder/tcc), else gcc, cc or tcc on the PATH. kind is 'cc' (GCC's options) or 'tcc'."""
    def kind_of(cmd):
        return 'tcc' if 'tcc' in os.path.basename(cmd).lower() else 'cc'

    def command(text):
        # (a compiler's path with a space in it, "C:\Program Files\...\gcc.exe", is one program, not a program and
        # its options: the whole of it when it names a file; else the program and its options, split at spaces)
        if os.path.isfile(text):
            return [text]
        return text.split()
    for given in (want, os.environ.get('CC')):
        if given and given.strip():
            cmd = command(given)
            return cmd, kind_of(cmd[0])

    for p in (os.path.join(ROOT, 'gcc', 'mingw64', 'bin', 'gcc.exe'), os.path.join(ROOT, 'gcc', 'bin', 'gcc'),
              os.path.join(ROOT, 'tcc', 'tcc.exe'), os.path.join(ROOT, 'tcc', 'tcc')):
        if runnable(p):
            return [p], kind_of(p)
    for name in ('gcc', 'cc', 'tcc'):
        p = shutil.which(name)
        if p:
            return [p], kind_of(name)
    raise BuildError('no C compiler: the release carries GCC and TinyCC in builder/ (unzip it again, whole), '
                     'or set CC')


def fallback_tcc():
    """The release's TinyCC, or tcc on the PATH: what a failed GCC build falls back on."""
    for p in (os.path.join(ROOT, 'tcc', 'tcc.exe'), os.path.join(ROOT, 'tcc', 'tcc'), shutil.which('tcc')):
        if p and runnable(p):
            return p
    return None


def compile_module(out, tag, cc=None):
    gen = os.path.join(out, 'gen')
    srcs = sorted(os.path.join(gen, f) for f in os.listdir(gen)
                  if f.endswith('.c') and (f.startswith('recomp_') or f.startswith('drv_')))
    srcs.append(os.path.join(ROOT, 'runtime', 'module_stubs.c'))
    target = os.path.join(out, module_name())
    tmp = target + '.new'
    cmd, kind = compiler(cc)
    flags = ['-w', '-DDS_MODULE', f'-DDS_MODULE_GAME={tag}_game',
             '-I' + os.path.join(ROOT, 'runtime'),
             '-I' + os.path.join(ROOT, 'third_party', 'pcrecomp', 'runtime', 'recomp16'), '-I' + gen]
    if os.name != 'nt':
        flags += ['-fPIC']
    try:
        if kind == 'cc':
            compile_gcc(out, cmd, flags, srcs, tmp)
        else:
            run_compiler(out, cmd + ['-shared'] + flags + ['-o', tmp] + srcs)
    except BuildError as e:
        t = fallback_tcc()
        if kind == 'tcc' or not t:
            raise
        say(f'      {os.path.basename(cmd[0])} failed; TinyCC instead (the game will run slower):')
        say('      ' + str(e).splitlines()[-1][:200])
        cmd, kind = [t], 'tcc'
        run_compiler(out, cmd + ['-shared'] + flags + ['-o', tmp] + srcs)
    if os.path.exists(target):
        os.remove(target)               # (Windows refuses while a game that runs has it open)
    shutil.rmtree(os.path.join(out, 'kept'), ignore_errors=True)       # (the last build: keep_build)
    os.replace(tmp, target)
    return target, os.path.basename(cmd[0])


def compiler_env(cmd):
    """The compiler's own folder first on the PATH: GCC finds as and ld there (builder/gcc/bin)."""
    env = dict(os.environ)
    env['PATH'] = os.path.dirname(os.path.abspath(cmd[0])) + os.pathsep + env.get('PATH', '')
    return env


def own_group():
    """Popen's arguments that put a program and its children in a process group of their own (POSIX), so
    that kill_tree ends them all: GCC runs cc1 and as, and gcc killed alone left cc1 running after the
    builder stopped (Codex, #224). On Windows the job object (kill_on_exit) ends them."""
    return {} if os.name == 'nt' else {'start_new_session': True}


def kill_tree(p):
    """End P and, on POSIX, every process of its group (own_group); then wait for P."""
    if p.poll() is None:
        try:
            if os.name == 'nt':
                p.kill()
            else:
                import signal
                os.killpg(p.pid, signal.SIGKILL)
        except (OSError, ProcessLookupError):
            try:
                p.kill()
            except OSError:
                pass
    elif os.name != 'nt':                       # (P gone, its children may not be: cc1 after gcc)
        try:
            import signal
            os.killpg(p.pid, signal.SIGKILL)
        except (OSError, ProcessLookupError):
            pass


def run_saying(argv, **kw):
    """subprocess.run with its output kept, saying every QUIET_LIMIT seconds that it is still at work:
    a step that printed nothing for minutes looked stalled to a player (Daaki, 2026-12-15). Polled a
    quarter of a second at a time, so the live line (Progress) moves meanwhile; the output goes to a
    file, not a pipe, which a tool with much to say could fill while nobody reads it."""
    import tempfile
    kw.setdefault('creationflags', NO_WINDOW)
    with tempfile.TemporaryFile() as said:
        p = subprocess.Popen(argv, stdout=said, stderr=subprocess.STDOUT, **own_group(), **kw)
        t0 = last = time.perf_counter()
        try:
            while p.poll() is None:
                PROGRESS.tick()
                time.sleep(0.25)
                now = time.perf_counter()
                if now - last >= QUIET_LIMIT and now - PROGRESS.last_said >= QUIET_LIMIT:
                    doing = PROGRESS.summary()
                    say(f'      still working ({elapsed(now - t0)})' + (f': {doing}' if doing else ''))
                    last = now
        finally:
            if p.poll() is None or p.returncode != 0:   # (a driver that died may leave collect2 and ld: #252)
                kill_tree(p); p.wait()
        said.seek(0)
        out = said.read().decode('utf-8', 'replace').replace('\r\n', '\n')
    return subprocess.CompletedProcess(argv, p.returncode, out)


def elapsed(seconds):
    seconds = int(seconds)
    return f'{seconds // 60} min {seconds % 60:02} s' if seconds >= 60 else f'{seconds} s'


def run_compiler(cwd, argv):
    try:
        p = run_saying(argv, cwd=cwd, creationflags=NO_WINDOW, env=compiler_env(argv))
    except OSError as e:
        raise BuildError(f'{argv[0]}: {e}')
    if p.stdout.strip():
        log(p.stdout)
    if p.returncode != 0:
        raise BuildError('the compiler stopped:\n' + '\n'.join(p.stdout.splitlines()[-15:]))


def cpu_times():
    """Busy and total host CPU ticks for the optional compile profile."""
    if os.name == 'nt':
        import ctypes
        from ctypes import wintypes
        idle, kernel, user = (wintypes.FILETIME() for _ in range(3))
        if ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user)):
            idle, kernel, user = ((t.dwHighDateTime << 32) + t.dwLowDateTime for t in (idle, kernel, user))
            return kernel + user - idle, kernel + user
    elif sys.platform.startswith('linux'):
        try:
            with open('/proc/stat') as stat:
                # user, nice, system, idle, iowait, irq, softirq, steal.
                ticks = list(map(int, stat.readline().split()[1:9]))
            return sum(ticks[:3] + ticks[5:7]), sum(ticks)
        except OSError:
            pass
    return None


# What one GCC run needs at its peak, per KB of C source (measured 2026-12-27 on Linux GCC with FASTER:
# 200 to 350 MB for files of 400 to 470 KB), with a margin for Windows' GCC: a build that started 16
# at once on a PC with 16 GB filled its memory, swapped and seemed to stall at "56 of 65 compiled".
MB = 1 << 20
NEED_PER_KB = MB
NEED_LEAST = 256 * MB
# Left out of -O1: a quarter to a half of GCC's time on the translated code, and up to four fifths of its
# memory (the register allocator by loops: 995 MB for one file of 400 KB, 215 without), for code of the
# same size that runs as fast (2026-12-27).
FASTER = ['-fira-region=one', '-fno-tree-dominator-opts', '-fno-tree-pta']
COMPILE_LIMIT = 1800            # seconds a file may take beside others before it is compiled again alone
                                # (35 s at most on Linux; one took over 9 minutes on Daaki's PC, 16 at once)
QUIET_LIMIT = 10                # seconds with no line before the builder says what it is still at


def free_memory():
    """Bytes of memory free for new work now, or None where it cannot be read."""
    if os.name == 'nt':
        try:
            import ctypes

            class Status(ctypes.Structure):
                _fields_ = [('dwLength', ctypes.c_ulong), ('dwMemoryLoad', ctypes.c_ulong)] + \
                           [(n, ctypes.c_ulonglong) for n in ('total', 'avail', 'total_page', 'avail_page',
                                                              'total_virtual', 'avail_virtual', 'avail_ext')]
            st = Status(); st.dwLength = ctypes.sizeof(Status)
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(st)):
                return st.avail
        except Exception:
            pass
        return None
    try:
        with open('/proc/meminfo') as f:
            for line in f:
                if line.startswith('MemAvailable:'):
                    return int(line.split()[1]) * 1024
    except (OSError, ValueError, IndexError):
        pass
    return None


def compile_need(src):
    """The memory one compile of src may take at its peak (NEED_PER_KB)."""
    return max(NEED_LEAST, os.path.getsize(src) // 1024 * NEED_PER_KB)


def compile_jobs():
    """How many compilers at most: the cores (16 at most), or DS_BUILD_JOBS."""
    try:
        want = int(os.environ.get('DS_BUILD_JOBS', '0'))
    except ValueError:
        want = 0
    return max(1, want if want > 0 else min(os.cpu_count() or 1, 16))


def kill_on_exit():
    """On Windows, put this builder in a job object that ends its compilers when it ends, however it
    ends (its window closed, Ctrl+C): a compiler left running held the build folder, so it could not be
    deleted (2026-12-15). Elsewhere the builder ends them itself (compile_gcc)."""
    global JOB
    if os.name != 'nt' or JOB:
        return
    try:
        import ctypes
        from ctypes import wintypes
        k = ctypes.windll.kernel32
        k.CreateJobObjectW.restype = wintypes.HANDLE
        k.GetCurrentProcess.restype = wintypes.HANDLE
        k.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
        k.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]

        class Basic(ctypes.Structure):
            _fields_ = [('PerProcessUserTimeLimit', ctypes.c_int64), ('PerJobUserTimeLimit', ctypes.c_int64),
                        ('LimitFlags', wintypes.DWORD), ('MinimumWorkingSetSize', ctypes.c_size_t),
                        ('MaximumWorkingSetSize', ctypes.c_size_t), ('ActiveProcessLimit', wintypes.DWORD),
                        ('Affinity', ctypes.c_size_t), ('PriorityClass', wintypes.DWORD),
                        ('SchedulingClass', wintypes.DWORD)]

        class Extended(ctypes.Structure):
            _fields_ = [('Basic', Basic), ('IoInfo', ctypes.c_uint64 * 6),
                        ('ProcessMemoryLimit', ctypes.c_size_t), ('JobMemoryLimit', ctypes.c_size_t),
                        ('PeakProcessMemoryUsed', ctypes.c_size_t), ('PeakJobMemoryUsed', ctypes.c_size_t)]
        job = k.CreateJobObjectW(None, None)
        info = Extended()
        info.Basic.LimitFlags = 0x2000 | 0x800        # KILL_ON_JOB_CLOSE, BREAKAWAY_OK
        if job and k.SetInformationJobObject(job, 9, ctypes.byref(info), ctypes.sizeof(info)) and \
                k.AssignProcessToJobObject(job, k.GetCurrentProcess()):
            JOB = job                                 # (kept open: its handle closes as the builder ends)
    except Exception:                                 # (a safety net only: never stop a build for it)
        pass


JOB = None


def stop_all(running):
    """End every compiler still running and wait for it: none is left holding the build folder."""
    for r in running:
        kill_tree(r['process'])                     # (and its children: cc1 and as outlive a gcc killed alone)
    for r in running:
        try:
            r['process'].wait(timeout=30)
        except (subprocess.TimeoutExpired, OSError):
            pass
        r['log'].close()


def gb(n):
    return f'{n / (1 << 30):.1f} GB'


def compile_gcc(out, cmd, flags, srcs, tmp):
    """GCC: each file on its own, as many at once as the machine has cores and free memory, then the
    link. A file that fails, or runs past COMPILE_LIMIT with others still compiling (short of memory)
    is compiled again on its own before the build is called failed; every compiler is ended when the
    build stops, and ten seconds with no line say what is still compiling."""
    obj = os.path.join(out, 'obj')
    shutil.rmtree(obj, ignore_errors=True)
    os.makedirs(obj)
    # runtime/dos.c supplies SOUND.CFG: MT-32, SB Pro FM or GUS music,
    # always with SB Pro digital sound. Keep all selectable drivers at -O1.
    sound_drivers = {'drv_02.c', 'drv_08.c', 'drv_11.c', 'drv_17.c'}
    objects = {src: os.path.join(obj, os.path.splitext(os.path.basename(src))[0] + '.o')
               for src in srcs}

    def opt_of(src):
        name = os.path.basename(src)
        return '-Og' if name.startswith('drv_') and name not in sound_drivers else '-O1'
    need = {src: compile_need(src) for src in srcs}
    jobs = compile_jobs()
    free = free_memory()
    budget = int(free * 0.8) if free else None
    # Start large files first, but keep the original link order. How many run at once is asked again as each
    # one ends, from the files running then: counted once, from the biggest files, a handheld with 5 GB free
    # compiled all 67 files of a build one at a time, 14 minutes (Daaki's ROG Ally, 2026-12-27).
    pending = sorted(srcs, key=os.path.getsize)
    alone = []                       # failed or too slow beside others: once more, on its own
    tried_alone = set()
    running, done = [], 0
    # (a file's share of the compile: its size squared, GCC's time growing faster than a
    # file's size: the mod's 4 MB recomp_033.c took 240 s where 1 MB files took 15)
    size = {src: (max(1, os.path.getsize(src)) / MB) ** 2 for src in srcs}
    all_size, done_size, file_time = sum(size.values()), 0, 0.0
    say(f'      GCC, up to {jobs} at a time: {len(srcs)} files' + (f', {gb(free)} of memory free' if free else ''))
    initial_cpu = cpu_times() if PROFILE is not None else None
    t0 = last_line = started = time.perf_counter()
    try:
        while pending or running or alone:
            # (a file to try again alone waits until nothing else runs; the others wait for it)
            while not running and alone:
                src = alone.pop()
                tried_alone.add(src)
                running.append(start_compile(cmd, flags, out, src, objects[src], opt_of(src)))
                running[-1]['solo'] = True
                started = running[-1]['started']
            # (nothing else starts while a file runs again alone: that run is its last chance)
            while pending and not alone and not any(r.get('solo') for r in running) and len(running) < jobs:
                # (the biggest file the memory has room for beside those running; any file when none runs)
                room = budget - sum(need[r['src']] for r in running) if running and budget else None
                src = next((x for x in reversed(pending) if room is None or need[x] <= room), None)
                if src is None:
                    break                                          # (not now: wait for memory)
                now_free = free_memory() if running else None
                if now_free is not None and now_free < min(need[src], 512 * MB):
                    break
                pending.remove(src)
                running.append(start_compile(cmd, flags, out, src, objects[src], opt_of(src)))
                started = running[-1]['started']
            for r in running:
                r['beside'] = max(r['beside'], len(running) - 1)
            time.sleep(0.05)
            now = time.perf_counter()
            for r in list(running):
                code = r['process'].poll()
                # (a file compiling alone is never stopped for time: on a slow PC it may just be slow)
                slow = (code is None and len(running) > 1 and r['src'] not in tried_alone
                        and now - r['started'] > COMPILE_LIMIT)
                if code is None and not slow:
                    continue
                name = os.path.basename(r['src'])
                if slow or code != 0:
                    # (a driver that failed may leave its children: gcc killed on its own, by the out-of-memory
                    #  killer say, left cc1 compiling after the builder stopped, #240; its group ends with it)
                    kill_tree(r['process'])
                    r['process'].wait()
                if PROFILE is not None:
                    PROFILE['files'][name] = now - r['started']
                running.remove(r); r['log'].close()
                with open(r['obj'] + '.log', errors='replace') as f:
                    text = f.read()
                if text.strip():
                    log(text)
                if slow or code != 0:
                    why = (f'{name} took over {elapsed(COMPILE_LIMIT)}' if slow
                           else f'the compiler stopped on {name} (code {code})')
                    if r['beside'] and r['src'] not in tried_alone:
                        say(f'      {why}, with others compiling (short of memory?): '
                            f'it is compiled again on its own')
                        alone.append(r['src'])
                        last_line = now
                        continue
                    raise BuildError(why + ':\n' + '\n'.join(text.splitlines()[-15:]))
                done += 1
                done_size += size[r['src']]
                file_time += now - r['started']
                if done % 8 == 0 or done == len(srcs):
                    say(f'      {done} of {len(srcs)} compiled ({100 * done // len(srcs)}%, {elapsed(now - t0)})')
                    last_line = now
            PROGRESS.doing(f'{done} of {len(srcs)} files done, {len(running)} compiling',
                           compile_part(now - t0, done_size, all_size, file_time, size, running, pending + alone,
                                        jobs, now))
            if running and now - last_line >= QUIET_LIMIT:
                say(compiling_line(done, len(srcs), now - t0, running, now))
                last_line = now
    finally:
        stop_all(running)
    link = time.perf_counter()
    if initial_cpu is not None:
        end_cpu = cpu_times()
        if end_cpu and end_cpu[1] > initial_cpu[1]:
            PROFILE['cpu_percent'] = 100 * (end_cpu[0] - initial_cpu[0]) / (end_cpu[1] - initial_cpu[1])
    PROGRESS.doing(f'{len(srcs)} of {len(srcs)} files done, linking', 1.0)
    run_compiler(out, cmd + ['-shared', '-o', tmp] + list(objects.values()))
    if PROFILE is not None:
        PROFILE.update(jobs=jobs, compile=link - t0, link=time.perf_counter() - link,
                       tail=link - started)
    shutil.rmtree(obj, ignore_errors=True)


def compile_part(spent, done_size, all_size, file_time, size, running, pending, jobs, now):
    """How far through the compile, 0 to 1, for the live line: the time spent against the time spent
    and still to come. One file's seconds go by its share (its size squared) at the rate the
    files done so far took; what is left is the longest file still to finish (a file is compiled on
    one core, so the biggest ones finish last, alone: the mod's 4 MB recomp_033.c took 4 of a ds1o
    build's 5 minutes here) or all that is left spread over the compilers, whichever is longer.
    Before a file is done, the shares done (none) and a share of the time spent."""
    if not done_size or spent <= 0:
        return min(0.5, done_size / all_size) if all_size else 0.0
    rate = file_time / done_size                                    # (one file's seconds a share)
    # (a file already past what its share should take is taken to be half way: its time so far again)
    left_each = [max(size[r['src']] * rate - (now - r['started']), 0.5 * (now - r['started']))
                 for r in running] + [size[src] * rate for src in pending]
    if not left_each:
        return 1.0
    left = max(max(left_each), sum(left_each) / max(1, jobs))
    return spent / (spent + left)


def compiling_line(done, total, spent, running, now):
    """The line for ten quiet seconds: how far, how long, the files still compiling (the longest
    first, four at most) and the memory free."""
    longest = sorted(running, key=lambda r: r['started'])
    names = ', '.join(f"{os.path.basename(r['src'])} ({elapsed(now - r['started'])})" for r in longest[:4])
    if len(longest) > 4:
        names += f' and {len(longest) - 4} more'
    free = free_memory()
    return (f'      {done} of {total} compiled ({100 * done // total}%, {elapsed(spent)}); still compiling {names}'
            + (f'; {gb(free)} of memory free' if free is not None else ''))


# A translated routine past this many characters of C is compiled with -Og, the rest of its file with
# -O1: GCC's time on one function grows much faster than its size, and the mod's helper has routines
# of 600 KB of C (DSCLOG's C00B0, C01C0, C01E0) and the game one of 800 KB (0A5BE; those were empty data,
# which tools/find_funcs.py skips since 2026-12-27: one routine is still past this, of 160 KB). The two files
# holding them took 240 and 283 s each at -O1, alone at the end of a ds1o build here (5 minutes in
# all; over 9 minutes on Daaki's PC); with their 11 biggest routines at -Og, 68 and 46 s (2026-12-15).
# Their memory too: recomp_006.c (2.5 MB, with the 800 KB routine) took 7.9 GB at its peak at -O1, and
# 1.9 GB so (recomp_033.c 3.9 GB, then 2.2 GB).
GIANT_FUNCTION = 150_000
FUNCTION_LINE = re.compile(r'^void \w+_fn_[0-9A-Fa-f]+\(CPU \*cpu\)\s*$')
LIGHTER = '__attribute__((optimize("Og")))\n'


def lighten_giants(src, obj):
    """SRC as it is, or a copy in OBJ with each routine past GIANT_FUNCTION marked for -Og (the
    generated file itself is left as the lifter wrote it); and how many were marked."""
    if not os.path.basename(src).startswith('recomp_') or os.path.getsize(src) < GIANT_FUNCTION:
        return src, 0
    with open(src, newline='') as f:
        lines = f.readlines()
    starts = [i for i, line in enumerate(lines) if FUNCTION_LINE.match(line)]
    if not starts:
        return src, 0
    sizes = {}
    for k, i in enumerate(starts):
        end = starts[k + 1] if k + 1 < len(starts) else len(lines)
        sizes[i] = sum(len(line) for line in lines[i:end])
    giants = {i for i, n in sizes.items() if n > GIANT_FUNCTION}
    if not giants:
        return src, 0
    copy = os.path.join(obj, os.path.basename(src))
    with open(copy, 'w', newline='') as f:
        f.write(f'#line 1 "{os.path.basename(src)}"\n')
        for i, line in enumerate(lines):
            if i in giants:
                f.write(LIGHTER.replace('\n', ' '))
            f.write(line)
    return copy, len(giants)


def start_compile(cmd, flags, out, src, o, opt):
    words = open(o + '.log', 'w')            # (the compiler's own; log() is build.log's)
    path, giants = lighten_giants(src, os.path.dirname(o)) if opt == '-O1' else (src, 0)
    if giants:
        log(f'{os.path.basename(src)}: {giants} routines over {GIANT_FUNCTION // 1000} KB of C at -Og\n')
    argv = cmd + ['-c', opt] + (FASTER if opt == '-O1' else []) + ['-fno-strict-aliasing'] + flags + ['-o', o, path]
    process = subprocess.Popen(argv, cwd=out, stdout=words, stderr=subprocess.STDOUT,
                               creationflags=NO_WINDOW, env=compiler_env(cmd), **own_group())
    return {'process': process, 'log': words, 'obj': o, 'src': src, 'started': time.perf_counter(),
            'beside': 0}                  # (the most compilers that ran beside it)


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
    # video memory, which a new helper does not move, mod_lists)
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
    keep_build(out)
    for stale in ('gen', 'functions.json', 'built-from.txt', 'timings.json'):
        p = os.path.join(out, stale)
        shutil.rmtree(p, ignore_errors=True) if os.path.isdir(p) else (os.path.exists(p) and os.remove(p))
    keys = (['read', 'plain', 'helper'] if plain else ['read']) + ['find', 'lift', 'drivers', 'compile', 'done']
    PROGRESS.begin(tag, out, keys)
    t0 = time.perf_counter()

    def step(text):
        key = keys[PROGRESS.index + 1]
        # (each step's line says when it began: the time since the build started)
        say(f'[{PROGRESS.index + 2}/{len(keys)}] {text}' + (f'  ({clock(time.perf_counter() - t0)})' if key != 'read' else ''))
        PROGRESS.step(key)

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
        mod_lists(out, plain_lists(out, tag, plain, game))
        known = seed(out, entries_name(tag, mod_dos), mod_dos)
        if same_helper:
            sys.path.insert(0, TOOLS)
            import entries_carry
            entries_carry.merge_into(out, same_helper)
        step('The helper\'s own routines, from its source')
        say(f'      {helper_seeds(out, helper)} of the helper\'s routines seeded')
    else:
        src = find(game, exe_name)
        if not src:
            raise BuildError(f'{game} has no {exe_name}')
        if tag in SIZES and os.path.getsize(src) != SIZES[tag]:
            raise BuildError(f'{src} is {os.path.getsize(src)} bytes, not the GOG release\'s {SIZES[tag]}: '
                             f'this builder knows only that one')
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
    step('Translating them to C')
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
        raise BuildError("The Loader's patched game or helper changed during this build. "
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

    global PROFILE
    report = os.path.join(args.out, 'timings.json')
    with tempfile.TemporaryDirectory(dir=os.path.abspath(args.out)) as folder:
        nasm_times = os.path.join(folder, 'nasm.txt')
        open(nasm_times, 'w').close()
        previous = os.environ.get('DS_NASM_TIMES')
        os.environ['DS_NASM_TIMES'] = nasm_times
        PROFILE = dict(tag=args.tag, tools={}, files={})
        start = time.perf_counter()
        try:
            build(args.tag, args.game, args.out, args.mod_dos, args.cc)
            if 'compile' in PROFILE:
                with open(nasm_times) as f:
                    PROFILE.update(total=time.perf_counter() - start, nasm=sum(map(float, f)))
                with open(report, 'w') as f:
                    json.dump(PROFILE, f, indent=2)
                    f.write('\n')
        finally:
            PROFILE = None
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
    PROGRESS.pipe = a.progress_pipe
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
    global LOG
    front_window()
    kill_on_exit()
    stop_on_terminate()
    # (UTF-8, whatever the system's encoding: a tool's words can hold any letter, and one that Windows'
    # encoding has no place for ended the build with nothing said)
    LOG = open(os.path.join(a.out, 'build.log'), 'w', encoding='utf-8', errors='replace')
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
        PROGRESS.finish('failed')
        if not isinstance(e, BuildError):
            import traceback
            log(traceback.format_exc())
        say(f'\nThe build stopped: {stop_reason(e, a.out)}\n(The whole log is {os.path.join(os.path.abspath(a.out), "build.log")}.)')
        if os.name == 'nt' and not a.no_pause and sys.stdin and sys.stdin.isatty():
            input('Press Enter to close this window.')
        return 1
    except BaseException:
        PROGRESS.finish('failed')
        raise
    PROGRESS.finish('done')
    total = int(time.perf_counter() - t0)
    say(f'Built in {clock(total)} ({total} seconds).')
    return 0


if __name__ == '__main__':
    sys.exit(main())
