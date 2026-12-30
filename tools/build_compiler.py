"""The compile step of tools/build_game.py: the translated C made into a game's module with the release's GCC (TinyCC
if GCC fails) or $CC, as many files at once as the machine has cores and memory for; and run_saying, which runs any
of a build's programs and keeps saying that it is at work."""
import os
import re
import shutil
import subprocess
import sys
import time

import build_progress
from build_progress import BuildError, elapsed, log, say

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repository, or the release's builder folder
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)      # (the compiler's runs: no console of their own on Windows)
# Optional developer profile (build_game.py's DS_BUILD_TIMINGS). Child Python tools append NASM time to a side file.
PROFILE = None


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
    raise BuildError('There is no C compiler. A release has GCC and TinyCC in its builder folder: unzip it again, '
                     'whole. Or set CC to a compiler of your own.')


def fallback_tcc():
    """The release's TinyCC, or tcc on the PATH: what a failed GCC build falls back on."""
    for p in (os.path.join(ROOT, 'tcc', 'tcc.exe'), os.path.join(ROOT, 'tcc', 'tcc'), shutil.which('tcc')):
        if p and runnable(p):
            return p
    return None


def module_name():
    return 'game.dll' if os.name == 'nt' else 'game.so'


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
                build_progress.PROGRESS.tick()
                time.sleep(0.25)
                now = time.perf_counter()
                if now - last >= QUIET_LIMIT and now - build_progress.PROGRESS.last_said >= QUIET_LIMIT:
                    doing = build_progress.PROGRESS.summary()
                    say(f'      still working ({elapsed(now - t0)})' + (f': {doing}' if doing else ''))
                    last = now
        finally:
            if p.poll() is None or p.returncode != 0:   # (a driver that died may leave collect2 and ld: #252)
                kill_tree(p); p.wait()
        said.seek(0)
        out = said.read().decode('utf-8', 'replace').replace('\r\n', '\n')
    return subprocess.CompletedProcess(argv, p.returncode, out)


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


# What one GCC run needs at its peak: NEED_BASE and NEED_PER_KB for each KB of C source. Measured 2026-12-27 with
# FASTER: on Linux 110 to 190 MB for files of 390 to 460 KB, 165 at most for one of 190 KB; the release's Windows GCC
# (under Wine) 340 for 460 KB. A build that started 16 at once on a PC with 16 GB filled its memory, swapped and seemed
# to stall at "56 of 65 compiled". Without FASTER it needs far more: PLAIN_PER_KB, and NEED_LEAST at the least.
MB = 1 << 20
NEED_BASE, NEED_PER_KB = 64 * MB, 7 * MB // 10
NEED_LEAST, PLAIN_PER_KB = 256 * MB, MB
# Left out of -O1: a quarter to a half of GCC's time on the translated code, and up to four fifths of its
# memory (the register allocator by loops: 995 MB for one file of 400 KB, 215 without), for code of the
# same size that runs as fast (2026-12-27). The two --param have GCC clear out what it no longer needs from 32 MB on,
# not from 128: about half the memory (350 MB to 190 at most) for about 3% more time, and every object file the same to the byte.
FASTER = ['-fira-region=one', '-fno-tree-dominator-opts', '-fno-tree-pta',
          '--param', 'ggc-min-heapsize=32768', '--param', 'ggc-min-expand=30']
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


def compile_need(src, faster=True):
    """The memory one compile of src may take at its peak, with FASTER or without."""
    kb = os.path.getsize(src) // 1024
    return NEED_BASE + kb * NEED_PER_KB if faster else max(NEED_LEAST, kb * PLAIN_PER_KB)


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


def faster_of(cmd):
    """FASTER, or none of it for a compiler that doesn't know GCC's names (clang stops at an unknown -f option).
    Asked with -###, which starts no cc1: the builder stopped meanwhile would have left it running."""
    try:
        asked = subprocess.run(cmd + FASTER + ['-###', '-E', '-x', 'c', os.devnull], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               creationflags=NO_WINDOW, env=compiler_env(cmd), timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return []
    return FASTER if asked.returncode == 0 else []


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
    faster = faster_of(cmd)
    need = {src: compile_need(src, bool(faster)) for src in srcs}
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
                running.append(start_compile(cmd, flags, out, src, objects[src], opt_of(src), faster))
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
                running.append(start_compile(cmd, flags, out, src, objects[src], opt_of(src), faster))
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
            build_progress.PROGRESS.doing(f'{done} of {len(srcs)} files done, {len(running)} compiling',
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
    build_progress.PROGRESS.doing(f'{len(srcs)} of {len(srcs)} files done, linking', 1.0)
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


def start_compile(cmd, flags, out, src, o, opt, faster):
    words = open(o + '.log', 'w')            # (the compiler's own; log() is build.log's)
    path, giants = lighten_giants(src, os.path.dirname(o)) if opt == '-O1' else (src, 0)
    if giants:
        log(f'{os.path.basename(src)}: {giants} routines over {GIANT_FUNCTION // 1000} KB of C at -Og\n')
    argv = cmd + ['-c', opt] + (faster if opt == '-O1' else []) + ['-fno-strict-aliasing'] + flags + ['-o', o, path]
    process = subprocess.Popen(argv, cwd=out, stdout=words, stderr=subprocess.STDOUT,
                               creationflags=NO_WINDOW, env=compiler_env(cmd), **own_group())
    return {'process': process, 'log': words, 'obj': o, 'src': src, 'started': time.perf_counter(),
            'beside': 0}                  # (the most compilers that ran beside it)
