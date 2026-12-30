"""What a build of a game says as it goes, for tools/build_game.py and its compiler (tools/build_compiler.py): the
lines in its window and build.log, and how far it has got (the live line, the window's title and progress.json).
BuildError, a build stopped for a reason a player is told, is here too, as both raise it."""
import json
import os
import shutil
import sys
import time


class BuildError(Exception):
    pass


LOG = None      # build.log, once build_game.py has opened it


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


def elapsed(seconds):
    seconds = int(seconds)
    return f'{seconds // 60} min {seconds % 60:02} s' if seconds >= 60 else f'{seconds} s'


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
              'lift': 'translating the routines to C', 'drivers': 'translating the sound drivers',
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
