#!/usr/bin/env python3
"""windows_desktop_check.py: the release started as a player starts it on Windows, on the runner's
real desktop, with the mouse and keys a player has (SendInput through ctypes) and pictures of the
whole screen (PIL's ImageGrab). After windows_loader_play.py has built the mod's game:

1. dsun.exe with no arguments: the picker (its Launch and Rebuild, and the Rebuild button lit
   under the pointer).
2. 1 and Return: Shattered Lands with the Obsidian Edition, handed to the Loader (its window, the
   dice log), the game in its own window; the intro skipped, the save loaded, the pointer moved
   over the wide map and the inventory, a picture at each step (one pointer only).
3. dsun.exe again, 1 and Return, while that game runs: the "A game is already running" box.

    python tests/windows_desktop_check.py --dsun rel/darksun-recompiled/dsun.exe \\
        --mod mod/obsidian-edition --sl-dir game/ds1 --rav-dir game/ds2 --out out/desktop

OUT gets NN-<what>.png (the whole screen: the game's pictures, so only ever encrypted) and
windows.txt (each step's visible windows: title, process, rectangle). Windows only.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import subprocess
import sys
import time

from PIL import ImageGrab

user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
user32.SetProcessDPIAware()

INPUT_MOUSE, INPUT_KEYBOARD = 0, 1
MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP = 0x0002, 0x0004
KEYEVENTF_KEYUP = 0x0002


class MOUSEINPUT(ctypes.Structure):
    _fields_ = [("dx", wt.LONG), ("dy", wt.LONG), ("mouseData", wt.DWORD), ("dwFlags", wt.DWORD),
                ("time", wt.DWORD), ("dwExtraInfo", ctypes.c_size_t)]


class KEYBDINPUT(ctypes.Structure):
    _fields_ = [("wVk", wt.WORD), ("wScan", wt.WORD), ("dwFlags", wt.DWORD), ("time", wt.DWORD),
                ("dwExtraInfo", ctypes.c_size_t)]


class _U(ctypes.Union):
    _fields_ = [("mi", MOUSEINPUT), ("ki", KEYBDINPUT), ("pad", ctypes.c_byte * 32)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", wt.DWORD), ("u", _U)]


def send(*inputs):
    arr = (INPUT * len(inputs))(*inputs)
    user32.SendInput(len(inputs), arr, ctypes.sizeof(INPUT))


def key(vk, hold=0.08):
    scan = user32.MapVirtualKeyW(vk, 0)
    down = INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(vk, scan, 0, 0, 0)))
    up = INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(vk, scan, KEYEVENTF_KEYUP, 0, 0)))
    send(down)
    time.sleep(hold)
    send(up)


def move(x, y):
    user32.SetCursorPos(int(x), int(y))


def click(x, y):
    move(x, y)
    time.sleep(0.15)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTDOWN, 0, 0))))
    time.sleep(0.12)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTUP, 0, 0))))


VK = {"ESC": 0x1B, "RET": 0x0D, "1": 0x31, "2": 0x32, "I": 0x49, "LSHIFT": 0xA0}


def process_name(pid):
    h = kernel32.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not h:
        return "?"
    buf = ctypes.create_unicode_buffer(1024)
    n = wt.DWORD(1024)
    ok = kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n))
    kernel32.CloseHandle(h)
    return os.path.basename(buf.value) if ok else "?"


def windows():
    """Visible top-level windows: (hwnd, title, process name, pid, client rect on screen)."""
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def each(hwnd, _):
        if not user32.IsWindowVisible(hwnd):
            return True
        n = user32.GetWindowTextLengthW(hwnd)
        title = ctypes.create_unicode_buffer(n + 1)
        user32.GetWindowTextW(hwnd, title, n + 1)
        pid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        r = wt.RECT()
        user32.GetClientRect(hwnd, ctypes.byref(r))
        p = wt.POINT(0, 0)
        user32.ClientToScreen(hwnd, ctypes.byref(p))
        if r.right > 0 and r.bottom > 0 and title.value:
            found.append((hwnd, title.value, process_name(pid.value), pid.value, (p.x, p.y, r.right, r.bottom)))
        return True
    user32.EnumWindows(each, 0)
    return found


class Run:
    def __init__(self, out):
        self.out = out
        self.n = 0
        self.notes = open(os.path.join(out, "windows.txt"), "w", encoding="utf-8")

    def shot(self, what):
        self.n += 1
        name = f"{self.n:02d}-{what}.png"
        ImageGrab.grab(all_screens=True).save(os.path.join(self.out, name))
        self.notes.write(f"== {name}\n")
        for hwnd, title, proc, pid, rect in windows():
            self.notes.write(f"  {proc} pid {pid} {rect} {title!r}\n")
        self.notes.flush()
        print("picture", name, flush=True)


def dsun_window(exclude=()):
    for hwnd, title, proc, pid, rect in windows():
        if proc.lower() == "dsun.exe" and pid not in exclude and rect[2] >= 400:
            return hwnd, title, pid, rect
    return None


def wait_for(pred, seconds):
    end = time.time() + seconds
    while time.time() < end:
        got = pred()
        if got:
            return got
        time.sleep(1)
    return None


def mailbox():
    """The calendar mailbox the Loader made for this game (calendarscreen.environment, %TEMP%\\tyr-*\\calendar):
    "W"/"C" once the program can show it, "PAG1..." ("TYR1..." from an older Loader) while a calendar waits or shows."""
    import glob
    got = []
    for f in glob.glob(os.path.join(os.environ.get("TEMP", "."), "tyr-*", "calendar")):
        try:
            with open(f, "rb") as h:
                got.append(f"{f}: {h.read(4)!r} ({os.path.getsize(f)} bytes)")
        except OSError as e:
            got.append(f"{f}: {e}")
    return got or ["no mailbox"]


def calendar_step(run, wide):
    """The Merchants' Calendar from the combat log's date (Daaki, 2026-12-19: nothing opened on Windows,
    the program having lost the mailbox's name): the pointer onto the date (wide 1120, 722), a click,
    pictures, and Escape only if a calendar is up (with nothing open it brings the game's EXIT question)."""
    print("calendar mailbox before:", mailbox(), flush=True)
    move(*wide(1300, 500))
    time.sleep(1)
    for step in range(6):
        move(*wide(1300 + (1120 - 1300) * (step + 1) / 6, 500 + (722 - 500) * (step + 1) / 6))
        time.sleep(0.05)
    time.sleep(1.5)
    run.shot("calendar-pointer-on-date")
    click(*wide(1120, 722))
    for t in range(6):
        time.sleep(0.5)
        print(f"calendar mailbox +{(t + 1) / 2}s:", mailbox(), flush=True)
    run.shot("calendar-after-click")
    time.sleep(3)
    run.shot("calendar-after-4s")
    shown = any(f"b'{magic}'" in m for m in mailbox() for magic in ("PAG1", "TYR1"))
    if shown:
        key(VK["ESC"])
    time.sleep(2)
    print("calendar mailbox after Esc:", mailbox(), flush=True)
    run.shot("calendar-after-esc")
    return shown


def calendar_only(a):
    """The calendar check on its own, in either game: the picker's mod entry (1 Shattered Lands, 2 Wake of
    the Ravager), the intro skipped, slot 1 loaded, then calendar_step. Exit 1 when no calendar showed."""
    dsun = os.path.abspath(a.dsun)
    home = os.path.dirname(dsun)
    os.makedirs(a.out, exist_ok=True)
    run = Run(a.out)
    sequel = a.play_ravager
    with open(os.path.join(home, "dsun.ini"), "a", encoding="utf-8") as f:
        f.write(f"ds1={os.path.abspath(a.sl_dir)}\nds2={os.path.abspath(a.rav_dir)}\nmod={os.path.abspath(a.mod)}\n")
    sys.path.insert(0, os.path.abspath(a.mod))
    from dsloader import launch
    launch.update_settings({launch.WIDE_SETTING: "960x540"})
    procs = []
    try:
        picker = subprocess.Popen([dsun], cwd=home)
        procs.append(picker)
        got = wait_for(lambda: dsun_window(), 20)
        if not got:
            run.shot("no-picker")
            print("FAIL: no picker window")
            return 1
        user32.SetForegroundWindow(got[0])
        time.sleep(1)
        key(VK["2" if sequel else "1"])
        time.sleep(0.3)
        run.shot("picker-chosen")
        key(VK["RET"])
        game = wait_for(lambda: dsun_window(exclude=(picker.pid,)), 90)
        time.sleep(8)
        if not game:
            run.shot("no-game")
            print("FAIL: no game window after Launch (see loader.log beside dsun.exe)")
            return 1
        hwnd, title, gpid, (x, y, cw, ch) = game
        print(f"game window {title!r} pid {gpid} at {x},{y} {cw}x{ch}", flush=True)
        # Both runs request 960x540. Earlier builds have no game frame.
        if (cw, ch) == (970, 573):
            x, y, cw, ch = x + 5, y + 28, cw - 10, ch - 33
        scale = min(cw / 1920, ch / 1080)
        ox, oy = x + (cw - 1920 * scale) / 2, y + (ch - 1080 * scale) / 2

        def guest(gx, gy):
            return ox + (160 + 5 * gx) * scale, oy + (40 + 5 * gy) * scale

        def wide(px, py):
            return ox + px * scale, oy + py * scale
        user32.SetForegroundWindow(hwnd)
        move(*wide(960, 540))
        time.sleep(4)
        for _ in range(5):  # (the intro: Shift skips the sequel's, Escape Shattered Lands')
            key(VK["LSHIFT" if sequel else "ESC"], hold=0.5 if sequel else 0.08)
            time.sleep(3)
        run.shot("title-menu")
        # (LOAD SAVED GAME, the first slot, LOAD: playtest/ravload_recomp.sh's for the sequel)
        load = ((159, 110), (127, 46), (252, 47)) if sequel else ((160, 106), (130, 67), (250, 48))
        click(*guest(*load[0]))
        time.sleep(8)
        run.shot("load-list")
        click(*guest(*load[1]))
        time.sleep(4)
        click(*guest(*load[2]))
        time.sleep(30)
        run.shot("loaded-map")
        if not calendar_step(run, wide):
            print("FAIL: no calendar after the click on the date")
            return 1
        print("calendar shown", flush=True)
        return 0
    finally:
        log = os.path.join(home, "loader.log")
        if os.path.exists(log):
            with open(log, encoding="utf-8", errors="replace") as f:
                print("loader.log:\n" + f.read()[-4000:])
        for hwnd, title, proc, pid, rect in windows():
            if proc.lower() in ("dsun.exe", "python.exe", "pythonw.exe", "py.exe") and pid != os.getpid():
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
        for p in procs:
            if p.poll() is None:
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
        run.notes.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dsun", required=True)
    ap.add_argument("--mod", required=True)
    ap.add_argument("--sl-dir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rav-dir", required=True, help="Wake of the Ravager's folder (the mod needs both games)")
    ap.add_argument("--play-ravager", action="store_true", help="with --calendar-only: Wake of the Ravager played")
    ap.add_argument("--calendar-only", action="store_true",
                    help="the picker's mod entry, the save in slot 1 loaded, the calendar from the date, and no more")
    a = ap.parse_args()
    if a.calendar_only:
        return calendar_only(a)
    dsun = os.path.abspath(a.dsun)
    home = os.path.dirname(dsun)
    os.makedirs(a.out, exist_ok=True)
    run = Run(a.out)
    with open(os.path.join(home, "dsun.ini"), "a", encoding="utf-8") as f:  # (a player's remembered folders)
        f.write(f"ds1={os.path.abspath(a.sl_dir)}\nds2={os.path.abspath(a.rav_dir)}\nmod={os.path.abspath(a.mod)}\n")
    # The Loader's Game window 960x540 (its Options' smallest 16:9 size), so the whole window is on the
    # runner's 1024x768 screen: the default 1280x720 hung off its left edge.
    sys.path.insert(0, os.path.abspath(a.mod))
    from dsloader import launch
    launch.update_settings({launch.WIDE_SETTING: "960x540"})
    w, h = user32.GetSystemMetrics(0), user32.GetSystemMetrics(1)
    print(f"screen {w}x{h}", flush=True)
    procs = []
    try:
        # 1. The picker
        picker = subprocess.Popen([dsun], cwd=home)
        procs.append(picker)
        got = wait_for(lambda: dsun_window(), 20)
        if not got:
            run.shot("no-picker")
            print("FAIL: no picker window")
            return 1
        hwnd, title, pid, (x, y, cw, ch) = got
        user32.SetForegroundWindow(hwnd)
        time.sleep(1)
        run.shot("picker")
        # (picker.c: the first button at (50, 157), 584 x 52; its Rebuild 80 x 23 at its bottom right)
        move(x + 300, y + 177)
        time.sleep(1)
        run.shot("picker-hover-launch")
        move(x + 50 + 584 - 12 - 40, y + 157 + 52 - 26 + 11)
        time.sleep(1)
        run.shot("picker-hover-rebuild")
        key(VK["1"])
        time.sleep(0.3)
        key(VK["RET"])
        # 2. The Loader and the game
        game = wait_for(lambda: dsun_window(exclude=(picker.pid,)), 90)
        time.sleep(8)
        run.shot("loader-and-game")
        if not game:
            print("FAIL: no game window after Launch (see loader.log beside dsun.exe)")
            return 1
        hwnd, title, gpid, (x, y, cw, ch) = game
        print(f"game window {title!r} pid {gpid} at {x},{y} {cw}x{ch}", flush=True)
        # Both runs request 960x540. Earlier builds have no game frame.
        if (cw, ch) == (970, 573):
            x, y, cw, ch = x + 5, y + 28, cw - 10, ch - 33
        scale = min(cw / 1920, ch / 1080)
        ox, oy = x + (cw - 1920 * scale) / 2, y + (ch - 1080 * scale) / 2

        def guest(gx, gy):  # (the game's 320x200 point on the screen: 5x at (160, 40) of the 1920x1080 picture)
            return ox + (160 + 5 * gx) * scale, oy + (40 + 5 * gy) * scale

        def wide(px, py):
            return ox + px * scale, oy + py * scale
        user32.SetForegroundWindow(hwnd)
        move(*wide(960, 540))
        time.sleep(4)
        for _ in range(5):
            key(VK["ESC"])
            time.sleep(3)
        run.shot("title-menu")
        for gx, gy in ((100, 60), (160, 106), (220, 150)):
            move(*guest(gx, gy))
            time.sleep(1.5)
            run.shot(f"title-pointer-{gx}-{gy}")
        click(*guest(160, 106))
        time.sleep(8)
        run.shot("load-list")
        click(*guest(130, 67))
        time.sleep(4)
        click(*guest(250, 48))
        time.sleep(30)
        run.shot("loaded-map")
        calendar_step(run, wide)
        for px, py in ((500, 400), (1400, 300), (1500, 800), (300, 900)):
            for step in range(6):  # (moving, as a player's hand: the doubled arrow showed while moving)
                move(*wide(960 + (px - 960) * (step + 1) / 6, 540 + (py - 540) * (step + 1) / 6))
                time.sleep(0.05)
            run.shot(f"map-pointer-{px}-{py}")
        key(VK["I"])
        time.sleep(5)
        run.shot("inventory")
        for px, py in ((138, 360), (700, 500), (1500, 820)):
            move(*wide(px, py))
            time.sleep(1.5)
            run.shot(f"inventory-pointer-{px}-{py}")
        click(*wide(138, 360))
        time.sleep(3)
        run.shot("inventory-kratchek")
        for px, py in ((138, 745), (1700, 420)):
            move(*wide(px, py))
            time.sleep(1.5)
            run.shot(f"inventory-kratchek-pointer-{px}-{py}")
        # Back to the map with Escape and the pointer moved on: the Ravager run left a second, smaller
        # arrow where the pointer was when the inventory shut (#150's case)
        key(VK["ESC"])
        time.sleep(3)
        run.shot("map-after-inventory")
        for px, py in ((600, 300), (1300, 700), (900, 850)):
            for step in range(6):
                move(*wide(1700 + (px - 1700) * (step + 1) / 6, 420 + (py - 420) * (step + 1) / 6))
                time.sleep(0.05)
            time.sleep(1)
            run.shot(f"map-after-inventory-pointer-{px}-{py}")
        # 3. A second start while the game runs
        second = subprocess.Popen([dsun], cwd=home)
        procs.append(second)
        got = wait_for(lambda: dsun_window(exclude=(picker.pid, gpid)), 20)
        if got:
            user32.SetForegroundWindow(got[0])
            time.sleep(1)
            run.shot("second-picker")
            key(VK["1"])
            time.sleep(0.3)
            key(VK["RET"])
            time.sleep(20)
            run.shot("already-running")
        else:
            run.shot("no-second-picker")
            print("FAIL: no second picker")
            return 1
        return 0
    finally:
        log = os.path.join(home, "loader.log")
        if os.path.exists(log):
            with open(log, encoding="utf-8", errors="replace") as f:
                print("loader.log:\n" + f.read()[-4000:])
        for hwnd, title, proc, pid, rect in windows():
            if proc.lower() in ("dsun.exe", "python.exe", "pythonw.exe", "py.exe") and pid != os.getpid():
                print(f"closing {proc} pid {pid} {title!r}")
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
        for p in procs:
            if p.poll() is None:
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
        run.notes.close()


if __name__ == "__main__":
    sys.exit(main())
