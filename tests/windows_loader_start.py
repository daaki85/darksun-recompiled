#!/usr/bin/env python3
"""windows_loader_start.py: the mod's Loader started from this program's start screen on Windows, as a player
does it, on the runner's real desktop (windows_desktop_check.py's mouse, keys and window list):

1. A first start of Shattered Lands (nothing built, nothing prepared): what is on the screen each second until
   the game is built and up; the Loader's window clicked while it makes the game's files, and whether Windows
   calls it "Not Responding".
2. The game's window closed, then the Loader's; a second start, timed; a third while that game runs.
3. Wake of the Ravager with a file cut short: the box that says why it didn't start.
4. The Loader's window on a 1280x720 screen: its rectangle.

    python tests/windows_loader_start.py --dsun D --mod M --sl-dir S --rav-dir R --out O

OUT gets pictures and windows.txt, only ever encrypted."""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from windows_desktop_check import VK, Run, click, key, user32, wait_for, windows  # noqa: E402

WM_CLOSE = 0x0010
LOADER, GAME, BUILD = "Obsidian Edition Loader", "(Obsidian Edition)", "Building"
FAILED = []


class DEVMODE(ctypes.Structure):
    _fields_ = [("name", wt.WCHAR * 32), ("spec", wt.WORD), ("driver", wt.WORD), ("size", wt.WORD), ("extra", wt.WORD),
                ("fields", wt.DWORD), ("position", wt.LONG * 2), ("orientation", wt.DWORD), ("fixed", wt.DWORD),
                ("color", wt.SHORT), ("duplex", wt.SHORT), ("yres", wt.SHORT), ("tt", wt.SHORT), ("collate", wt.SHORT),
                ("form", wt.WCHAR * 32), ("logpixels", wt.WORD), ("bpp", wt.DWORD), ("w", wt.DWORD), ("h", wt.DWORD),
                ("flags", wt.DWORD), ("hz", wt.DWORD), ("rest", wt.DWORD * 8)]


def screen(w, h):
    """The screen W by H, when the machine has that mode; what it is now."""
    mode, n, have = DEVMODE(), 0, set()
    mode.size = ctypes.sizeof(mode)
    while user32.EnumDisplaySettingsW(None, n, ctypes.byref(mode)):
        have.add((mode.w, mode.h))
        if (mode.w, mode.h) == (w, h):
            mode.fields = 0x80000 | 0x100000  # (DM_PELSWIDTH, DM_PELSHEIGHT)
            user32.ChangeDisplaySettingsW(ctypes.byref(mode), 0)
            break
        n += 1
    else:
        print(f"no {w}x{h} mode; there are {sorted(have)}")
    time.sleep(2)
    print(f"screen {user32.GetSystemMetrics(0)}x{user32.GetSystemMetrics(1)}", flush=True)


def find(*words, exclude=()):
    for hwnd, title, proc, pid, rect in windows():
        if all(word in title for word in words) and pid not in exclude and proc.lower() in ("dsun.exe", "python.exe", "pythonw.exe"):
            return hwnd, title, pid, rect
    return None


def box_text(hwnd):
    """The words in a dialog, its labels' and buttons'."""
    out = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def each(child, _):
        buf = ctypes.create_unicode_buffer(4000)
        user32.SendMessageTimeoutW(child, 0x000D, 4000, buf, 2, 1000, None)
        if buf.value:
            out.append(buf.value)
        return True
    user32.EnumChildWindows(hwnd, each, 0)
    return out


def check(ok, what):
    print(("ok: " if ok else "FAIL: ") + what, flush=True)
    if not ok:
        FAILED.append(what)


def from_picker(dsun, digit):
    """The start screen opened and its entry DIGIT pressed: the time of the press."""
    picker = subprocess.Popen([dsun], cwd=os.path.dirname(dsun))
    got = wait_for(lambda: next(((h, t, p, r) for h, t, n, p, r in windows() if p == picker.pid), None), 30)
    if not got:
        raise RuntimeError("no start screen")
    user32.SetForegroundWindow(got[0])
    time.sleep(1)
    key(VK[digit])
    time.sleep(0.3)
    key(VK["RET"])
    return time.time(), picker


def watch(run, name, t0, until, seconds, shots=(), poke=False, skip=None):
    """What is on the screen until UNTIL() or SECONDS: each change of the windows told, a picture at each change
    and at SHOTS seconds; POKE: the Loader's window clicked as it works. The Loader's times: first seen, hung."""
    before, shots, first, hung, poked, titled, answered = None, list(shots), None, 0, 0, False, False
    while time.time() - t0 < seconds:
        now = time.time() - t0
        seen = [(t, n, r) for h, t, n, p, r in windows() if n.lower() in ("dsun.exe", "python.exe", "pythonw.exe")]
        titled = titled or any("Not Responding" in t for t, _, _ in seen)
        if seen != before:
            print(f"  {now:5.1f} s: " + ("; ".join(f"{t!r} {r}" for t, n, r in seen) or "nothing on the screen"), flush=True)
            run.shot(f"{name}-{int(now):03d}s")
            before = seen
        elif shots and now >= shots[0]:
            run.shot(f"{name}-{int(now):03d}s")
        while shots and now >= shots[0]:
            shots.pop(0)
        question = [h for h, t, n, p, r in windows() if n.lower() == "dsun.exe" and p != skip and GAME not in t and BUILD not in t]
        if question and first and now > first + 2 and not answered:  # (the build question: Return is Build it)
            print(f"  {now:5.1f} s: the build question, answered with Return", flush=True)
            time.sleep(2)
            run.shot(f"{name}-build-question")
            user32.SetForegroundWindow(question[0])
            time.sleep(0.5)
            key(VK["RET"])
            answered = True
        loader = find(LOADER)
        if loader:
            first = first or now
            hung += bool(user32.IsHungAppWindow(loader[0]))
            if poke and poked < 6 and now > first + 2:
                x, y, w, h = loader[3]
                click(x + w // 2, y + h - 60)
                poked += 1
        if until():
            break
        time.sleep(0.7)
    print(f"  the Loader's window first seen at {first and round(first, 1)} s; hung in {hung} looks; "
          f"titled Not Responding: {titled}", flush=True)
    return first, titled


def close(got):
    if got:
        user32.PostMessageW(got[0], WM_CLOSE, 0, 0)


def began():
    """When each running dsun.exe began, by Windows' own word."""
    said = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-Process dsun -ErrorAction SilentlyContinue | ForEach-Object "
                           "{ ([DateTimeOffset]$_.StartTime).ToUnixTimeMilliseconds() }"], capture_output=True, text=True).stdout
    return [int(line) / 1000 for line in said.split()]


def both(run, a, dsun, home):
    """Build both chosen, and the Loader's window closed as it makes the second game's files: no second build."""
    t0, picker = from_picker(dsun, "1")

    def of_game():
        return [(h, t) for h, t, n, p, r in windows() if n.lower() == "dsun.exe" and p != picker.pid]
    check(bool(wait_for(of_game, 120)), "the build question comes up")
    time.sleep(3)
    user32.SetForegroundWindow(of_game()[0][0])
    time.sleep(0.5)
    run.shot("both-question")
    x, y, w, h = next(r for hwnd, t, n, p, r in windows() if n.lower() == "dsun.exe" and p != picker.pid)
    click(x + w // 2, y + int(h * 0.83))  # (Build both, the middle one of its three buttons)
    check(bool(wait_for(lambda: [t for _, t in of_game() if BUILD in t], 30)), "the first game is being built")
    while of_game() and time.time() - t0 < 900:
        time.sleep(0.2)
    check(not of_game(), "the first build ends")
    time.sleep(3)
    run.shot("both-between")
    check(not began(), "the second game's files are being made")
    close(find(LOADER))
    closed = time.time()
    print(f"  the window's close sent at {closed:.2f}", flush=True)
    check(bool(wait_for(lambda: not find(LOADER), 120)), "the window goes")
    time.sleep(20)
    run.shot("both-after")
    late = began()
    print(f"  dsun.exe began at {late}", flush=True)
    check(not late, "no second build starts")
    with open(os.path.join(home, "loader.log"), encoding="utf-8", errors="replace") as f:
        said = f.read()
    for word in ("Traceback", "invalid command", "can't invoke"):
        check(word not in said, f"no {word!r} in loader.log")


def early(run, a, dsun, home):
    """The Loader's window closed at once, while the files are made, and under a failed start's box: gone with no
    game after it and nothing in loader.log; then a start as ever, which the lock lets through."""
    def programs(but):
        return [t for h, t, n, p, r in windows() if n.lower() == "dsun.exe" and p != but]

    def gone(picker, what, closed=0.0):
        check(bool(wait_for(lambda: not find(LOADER), 90)), f"closed {what}: the window goes")
        after = []
        for _ in range(20):
            time.sleep(1)
            after += [t for t in programs(picker.pid) if t not in after]
        run.shot("early-" + what.replace(" ", "-"))
        late = [t for t in began() if t > closed]
        print(f"  dsun.exe began at {began()}", flush=True)
        check(not after or (closed and not late), f"closed {what}: no game starts after it {after or ''}")
        for h, t, n, p, r in windows():  # (what came up all the same, out of the next step's way)
            if n.lower() == "dsun.exe":
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(p)], capture_output=True)

    steps = ((5, "as the files are made"), (0, "at once"), (0, "at once again"), *((n / 10, f"{n} tenths on") for n in range(3, 11)))  # (made once, they are kept: in this order)
    for wait, what in steps:
        print("==", what, flush=True)
        _, picker = from_picker(dsun, "1")
        while not find(LOADER):
            time.sleep(0.02)
        seen = time.time()
        time.sleep(wait)
        close(find(LOADER))
        closed = time.time()
        print(f"  the window seen at {seen:.2f}, its close sent at {closed:.2f}", flush=True)
        gone(picker, what, closed)
    print("== under a box", flush=True)
    path = next(os.path.join(a.rav_dir, n) for n in os.listdir(a.rav_dir) if n.lower() == "gpldata.gff")
    with open(path, "rb") as f:
        whole = f.read()
    with open(path, "wb") as f:
        f.write(whole[:3000])
    _, picker = from_picker(dsun, "2")

    def boxed():
        return [h for h, t, n, p, r in windows() if n.lower().startswith("python") and LOADER not in t]
    check(bool(wait_for(boxed, 90)), "a box says why")
    run.shot("early-box")
    close(find(LOADER))
    time.sleep(2)
    if boxed():
        user32.SetForegroundWindow(boxed()[0])
        key(VK["RET"])
    gone(picker, "under a box")
    check(not boxed(), "the box goes too")
    with open(path, "wb") as f:
        f.write(whole)
    print("== a start after them", flush=True)
    _, picker = from_picker(dsun, "1")
    check(bool(wait_for(lambda: [t for t in programs(picker.pid) if t], 120)), "the next start gets to the build question")
    time.sleep(3)
    run.shot("early-next-start")
    with open(os.path.join(home, "loader.log"), encoding="utf-8", errors="replace") as f:
        said = f.read()
    for word in ("Traceback", "invalid command", "can't invoke"):
        check(word not in said, f"no {word!r} in loader.log")


def main():
    ap = argparse.ArgumentParser()
    for name in ("dsun", "mod", "sl-dir", "rav-dir", "out"):
        ap.add_argument("--" + name, required=True)
    ap.add_argument("--early", action="store_true", help="only the window closed early")
    ap.add_argument("--both", action="store_true", help="only Build both, its second build closed")
    a = ap.parse_args()
    dsun, home = os.path.abspath(a.dsun), os.path.dirname(os.path.abspath(a.dsun))
    os.makedirs(a.out, exist_ok=True)
    run = Run(a.out)
    with open(os.path.join(home, "dsun.ini"), "a", encoding="utf-8") as f:
        f.write(f"ds1={os.path.abspath(a.sl_dir)}\nds2={os.path.abspath(a.rav_dir)}\nmod={os.path.abspath(a.mod)}\n")
    try:
        screen(1920, 1080)
        if a.early or a.both:
            (early if a.early else both)(run, a, dsun, home)
            return 1 if FAILED else 0
        print("== 1. a first start", flush=True)
        t0, picker = from_picker(dsun, "1")
        first, titled = watch(run, "first", t0, lambda: find(GAME), 900, (3, 6, 9, 12, 16, 20, 25, 30, 60, 180), poke=True, skip=picker.pid)
        check(first is not None and first < 12, "the Loader's window is up within 12 s of the start")
        check(not titled, "Windows never titles it Not Responding")
        check(bool(find(GAME)), "the game comes up")
        time.sleep(10)
        run.shot("first-game-up")
        close(find(GAME))
        time.sleep(6)
        check(not find(GAME), "the game's window closes")
        user32.SetForegroundWindow((find(LOADER) or (0,))[0])
        time.sleep(1)
        run.shot("first-game-closed")
        close(find(LOADER))
        check(bool(wait_for(lambda: not find(LOADER), 15)), "the Loader's window closes")

        print("== 2. a second start, and a third while it runs", flush=True)
        t0, _ = from_picker(dsun, "1")
        watch(run, "second", t0, lambda: find(GAME), 120)
        check(bool(find(GAME)), "the game comes up again")
        time.sleep(8)
        run.shot("second-game-up")
        t0, third = from_picker(dsun, "1")
        time.sleep(12)
        run.shot("third-while-running")
        said = [t for h, t, n, p, r in windows() if p == third.pid]
        print("  the third start's windows:", said, flush=True)
        check(bool(said), "the third start says something")
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(third.pid)], capture_output=True)
        close(find(GAME))
        time.sleep(5)
        close(find(LOADER))
        wait_for(lambda: not find(LOADER), 15)

        print("== 3. a start that fails", flush=True)
        path = next(os.path.join(a.rav_dir, n) for n in os.listdir(a.rav_dir) if n.lower() == "gpldata.gff")
        with open(path, "rb") as f:
            whole = f.read()
        with open(path, "wb") as f:
            f.write(whole[:3000])
        t0, _ = from_picker(dsun, "2")

        def boxed():
            return [(h, t) for h, t, n, p, r in windows() if n.lower().startswith("python") and LOADER not in t]
        watch(run, "failing", t0, boxed, 90)
        time.sleep(1)
        run.shot("failing-told")
        for h, t in boxed():
            print("  the box:", repr(t), box_text(h), flush=True)
        check(bool(boxed()), "a box says why")
        key(VK["RET"])
        time.sleep(2)
        run.shot("failing-after-ok")
        check(bool(find(LOADER)), "the Loader stays open after it")
        close(find(LOADER))
        wait_for(lambda: not find(LOADER), 15)
        with open(path, "wb") as f:
            f.write(whole)

        print("== 4. the Loader's window on a small screen", flush=True)
        screen(1280, 720)
        python = next(p for p in (os.path.join(home, "python", "pythonw.exe"), os.path.join(home, "builder", "python", "pythonw.exe"),
                                  sys.executable) if os.path.exists(p))
        subprocess.Popen([python, "-m", "dsloader", "view"], cwd=a.mod)
        got = wait_for(lambda: find(LOADER), 30)
        time.sleep(3)
        run.shot("small-screen")
        got = find(LOADER)
        print("  the window:", got and got[3], flush=True)
        if got:
            r = wt.RECT()
            user32.GetWindowRect(got[0], ctypes.byref(r))
            w, h = user32.GetSystemMetrics(0), user32.GetSystemMetrics(1)
            print(f"  its frame: {r.left},{r.top} to {r.right},{r.bottom} on {w}x{h}", flush=True)
            check(r.left >= -10 and r.top >= -2 and r.right <= w + 18 and r.bottom <= h, "the whole window is on the screen")
        else:
            check(False, "the Loader's window opens by itself")
        return 1 if FAILED else 0
    finally:
        run.shot("end")
        for name in ("loader.log", "dsun-picker.log"):
            path = os.path.join(home, name)
            if os.path.exists(path):
                with open(path, encoding="utf-8", errors="replace") as f:
                    print(f"{name}:\n" + f.read()[-6000:])
        for hwnd, title, proc, pid, rect in windows():
            if proc.lower() in ("dsun.exe", "python.exe", "pythonw.exe") and pid != os.getpid():
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
        run.notes.close()


if __name__ == "__main__":
    sys.exit(main())
