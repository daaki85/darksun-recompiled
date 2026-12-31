#!/usr/bin/env python3
"""windows_install_pictures.py: pictures of installing the release on Windows, as a player does it,
for docs/PLAYING.md's "Installing on Windows" (and the README's short version). On the runner's
real desktop, with the mouse and keys a player has (SendInput) and pictures of the whole screen:

1. The zip in Downloads (marked as downloaded from the internet, as a browser marks it), its
   right-click menu, and Extract All's window with C:\\Games typed in.
2. The extracted folder, and dsun.exe double-clicked (opened through the shell, as Explorer opens
   it): whatever Windows shows for a downloaded program (SmartScreen, or the security warning).
3. The picker with Wake of the Ravager not found: its button clicked, the box that asks for the folder or the
   installer, and the folder window, cancelled. Then Pick installer: GOG's installer (--installer), the folder
   window's first choice as the place, the files coming out and the picker with the game found. The unpacked game is then removed.
4. Both games in GOG's folders: the picker (Build), Shattered Lands without the mod chosen, the
   build question, Build it, the build window as it goes, and the game's first screen.
5. The Obsidian Edition: the mod's release zip extracted, this zip extracted into the mod's folder,
   the picker there (the OBSIDIAN EDITION buttons), Shattered Lands with the mod: the Loader, the
   build, the game.

    python tests/windows_install_pictures.py --zip Downloads/darksun-recompiled-windows-x64.zip \\
        --sl-dir game/ds1 --rav-dir game/ds2 --mod mod/obsidian-edition \\
        --mod-zip modrel/Dark-Sun-Shattered-Lands-Obsidian-Edition-X.zip --out out/install

OUT gets NN-<what>.png (the whole screen; the game's pictures among them, so only ever encrypted)
and windows.txt (each picture's foreground window and visible windows, with their rectangles, for
cropping). Windows only.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import shutil
import subprocess
import sys
import time

from PIL import ImageGrab

user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
dwmapi = ctypes.windll.dwmapi
user32.SetProcessDPIAware()

INPUT_MOUSE, INPUT_KEYBOARD = 0, 1
MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP = 0x0002, 0x0004
MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP = 0x0008, 0x0010
KEYEVENTF_KEYUP, KEYEVENTF_UNICODE = 0x0002, 0x0004
VK = {"ESC": 0x1B, "RET": 0x0D, "TAB": 0x09, "SHIFT": 0x10, "CTRL": 0x11, "ALT": 0x12, "F10": 0x79,
      "A": 0x41, "R": 0x52, "SPACE": 0x20}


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


def kdown(vk):
    send(INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(vk, user32.MapVirtualKeyW(vk, 0), 0, 0, 0))))


def kup(vk):
    send(INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(vk, user32.MapVirtualKeyW(vk, 0), KEYEVENTF_KEYUP, 0, 0))))


def key(vk, *mods, hold=0.08):
    for m in mods:
        kdown(m)
    kdown(vk)
    time.sleep(hold)
    kup(vk)
    for m in reversed(mods):
        kup(m)
    time.sleep(0.15)


def digit(d):
    key(0x30 + d)


def type_text(s):
    for ch in s:
        send(INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(0, ord(ch), KEYEVENTF_UNICODE, 0, 0))))
        send(INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(0, ord(ch), KEYEVENTF_UNICODE | KEYEVENTF_KEYUP, 0, 0))))
        time.sleep(0.02)


def move(x, y):
    user32.SetCursorPos(int(x), int(y))


def click(x, y):
    move(x, y)
    time.sleep(0.2)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTDOWN, 0, 0))))
    time.sleep(0.12)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTUP, 0, 0))))


def drag(x0, y0, x1, y1, alt=False):
    """A left-button drag (with Alt held when ALT): the windows have no title bar (2026-12-19)."""
    if alt:
        kdown(VK["ALT"])
    move(x0, y0)
    time.sleep(0.3)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTDOWN, 0, 0))))
    for i in range(1, 13):
        time.sleep(0.05)
        move(x0 + (x1 - x0) * i // 12, y0 + (y1 - y0) * i // 12)
    time.sleep(0.2)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_LEFTUP, 0, 0))))
    if alt:
        kup(VK["ALT"])
    time.sleep(0.8)


def right_click(x, y):
    move(x, y)
    time.sleep(0.2)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_RIGHTDOWN, 0, 0))))
    time.sleep(0.12)
    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, MOUSEEVENTF_RIGHTUP, 0, 0))))


class DEVMODEW(ctypes.Structure):
    _fields_ = [("dmDeviceName", wt.WCHAR * 32), ("dmSpecVersion", wt.WORD), ("dmDriverVersion", wt.WORD),
                ("dmSize", wt.WORD), ("dmDriverExtra", wt.WORD), ("dmFields", wt.DWORD),
                ("dmPositionX", wt.LONG), ("dmPositionY", wt.LONG), ("dmDisplayOrientation", wt.DWORD),
                ("dmDisplayFixedOutput", wt.DWORD), ("dmColor", ctypes.c_short), ("dmDuplex", ctypes.c_short),
                ("dmYResolution", ctypes.c_short), ("dmTTOption", ctypes.c_short), ("dmCollate", ctypes.c_short),
                ("dmFormName", wt.WCHAR * 32), ("dmLogPixels", wt.WORD), ("dmBitsPerPel", wt.DWORD),
                ("dmPelsWidth", wt.DWORD), ("dmPelsHeight", wt.DWORD), ("dmDisplayFlags", wt.DWORD),
                ("dmDisplayFrequency", wt.DWORD), ("dmICM", wt.DWORD * 8)]


def bigger_screen():
    """The runner's screen at 1600x900 or so when its display takes it (1024x768 left the Loader's
    window hanging off the edge)."""
    for w, h in ((1600, 900), (1680, 1050), (1440, 900), (1366, 768), (1280, 1024)):
        dm = DEVMODEW()
        dm.dmSize = ctypes.sizeof(DEVMODEW)
        if not user32.EnumDisplaySettingsW(None, -1, ctypes.byref(dm)):
            return
        dm.dmPelsWidth, dm.dmPelsHeight = w, h
        dm.dmFields = 0x80000 | 0x100000  # DM_PELSWIDTH | DM_PELSHEIGHT
        r = user32.ChangeDisplaySettingsW(ctypes.byref(dm), 0)
        print(f"screen {w}x{h}: {'set' if r == 0 else f'refused ({r})'}", flush=True)
        if r == 0:
            time.sleep(3)
            return


def process_name(pid):
    h = kernel32.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not h:
        return "?"
    buf = ctypes.create_unicode_buffer(1024)
    n = wt.DWORD(1024)
    ok = kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n))
    kernel32.CloseHandle(h)
    return os.path.basename(buf.value) if ok else "?"


def frame(hwnd):
    """The window's rectangle on the screen as drawn (DWM's bounds, without the invisible borders)."""
    r = wt.RECT()
    if dwmapi.DwmGetWindowAttribute(hwnd, 9, ctypes.byref(r), ctypes.sizeof(r)) != 0:  # DWMWA_EXTENDED_FRAME_BOUNDS
        user32.GetWindowRect(hwnd, ctypes.byref(r))
    return (r.left, r.top, r.right, r.bottom)


def info(hwnd):
    n = user32.GetWindowTextLengthW(hwnd)
    title = ctypes.create_unicode_buffer(n + 1)
    user32.GetWindowTextW(hwnd, title, n + 1)
    cls = ctypes.create_unicode_buffer(256)
    user32.GetClassNameW(hwnd, cls, 256)
    pid = wt.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    return title.value, cls.value, process_name(pid.value), pid.value


def windows():
    """Visible top-level windows, top first: (hwnd, title, class, process, pid, frame)."""
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def each(hwnd, _):
        if user32.IsWindowVisible(hwnd):
            t, c, p, pid = info(hwnd)
            f = frame(hwnd)
            if f[2] - f[0] > 20 and f[3] - f[1] > 20:
                found.append((hwnd, t, c, p, pid, f))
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
        fg = user32.GetForegroundWindow()
        t, c, p, pid = info(fg) if fg else ("", "", "", 0)
        self.notes.write(f"== {name}\n  foreground {frame(fg) if fg else None} {p} {c!r} {t!r}\n")
        for hwnd, title, cls, proc, pid, f in windows():
            self.notes.write(f"  {f} {proc} pid {pid} {cls!r} {title!r}\n")
        self.notes.flush()
        print("picture", name, "| foreground:", p, repr(t), flush=True)


def wait_for(pred, seconds, step=0.5):
    end = time.time() + seconds
    while time.time() < end:
        got = pred()
        if got:
            return got
        time.sleep(step)
    return None


def find(proc=None, title=None, cls=None, exclude=()):
    for w in windows():
        hwnd, t, c, p, pid, f = w
        if pid in exclude:
            continue
        if proc and p.lower() != proc.lower():
            continue
        if title and title.lower() not in t.lower():
            continue
        if cls and cls != c:
            continue
        return w
    return None


def front(w):
    if w:
        user32.ShowWindow(w[0], 9)  # SW_RESTORE
        # (Windows lets a process bring a window forward only after its own input: an Alt tap first)
        key(VK["ALT"])
        user32.SetForegroundWindow(w[0])
        time.sleep(0.8)


def close_explorer_windows():
    for hwnd, t, c, p, pid, f in windows():
        if p.lower() == "explorer.exe" and c == "CabinetWClass":
            user32.PostMessageW(hwnd, 0x0010, 0, 0)  # WM_CLOSE
    time.sleep(1.5)


def kill_dsun():
    subprocess.run(["taskkill", "/F", "/IM", "dsun.exe", "/T"], capture_output=True)
    for hwnd, t, c, p, pid, f in windows():
        if p.lower() in ("python.exe", "pythonw.exe", "py.exe") and pid != os.getpid():
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
    time.sleep(2)


def picker_window(exclude=()):
    w = find(proc="dsun.exe", exclude=exclude)
    return w if w and w[5][2] - w[5][0] >= 400 else None


def extract_with_wizard(run, zip_path, dest, tag):
    """Explorer's Extract All (the zip's own verb), DEST typed in, Extract pressed."""
    folder, name = os.path.split(zip_path)
    ps = ("$s = New-Object -ComObject Shell.Application; "
          f"$s.Namespace('{folder}').ParseName('{name}').InvokeVerb('extract'); Start-Sleep 900")
    sh = subprocess.Popen(["powershell", "-NoProfile", "-Command", ps], creationflags=0x08000000)  # CREATE_NO_WINDOW
    wiz = wait_for(lambda: find(title="Extract Compressed"), 30)
    if not wiz:
        run.shot(f"{tag}-no-extract-window")
        print("FAIL: no Extract Compressed (Zipped) Folders window")
        return False
    front(wiz)
    time.sleep(1)
    move(user32.GetSystemMetrics(0) - 30, user32.GetSystemMetrics(1) // 2)
    run.shot(f"{tag}-extract-window")
    key(VK["A"], VK["CTRL"])
    type_text(dest)
    time.sleep(0.5)
    run.shot(f"{tag}-extract-window-typed")
    key(VK["RET"])
    # (Show extracted files when complete: Explorer opens the folder it made)
    got = wait_for(lambda: not find(title="Extract Compressed") and find(cls="CabinetWClass", title=os.path.basename(dest.rstrip("\\"))), 60)
    time.sleep(2)
    if got:
        front(got)
    run.shot(f"{tag}-extracted")
    sh.kill()
    return True


def unpack_installer(run, installer, home):
    """The picker's Wake of the Ravager, Pick installer, and the folder window's first choice for its place: whether the
    game came out."""
    home_of = os.environ["USERPROFILE"]                  # (that choice is the player's folder on one Windows, the desktop on another)
    places = [os.path.join(at, "Dark Sun Wake of the Ravager") for at in (home_of, os.path.join(home_of, "Desktop"))]
    front(picker_window())
    digit(4)
    time.sleep(0.5)
    key(VK["RET"])
    time.sleep(3)
    front(picker_window())
    key(VK["TAB"])                                       # (an arrow sent like this comes as the number pad's 4)
    key(VK["TAB"])
    time.sleep(0.5)
    run.shot("pick-installer-lit")
    key(VK["RET"])
    if not wait_for(lambda: find(title="Pick the installer"), 20):
        run.shot("no-file-window")
        print("FAIL: Pick installer opened no window for the file")
        return False
    time.sleep(2)
    run.shot("installer-window")
    type_text(installer)
    key(VK["RET"])
    place = wait_for(lambda: find(title="Browse For Folder"), 60)
    if not place:
        run.shot("no-place-window")
        print("FAIL: no window for the place")
        return False
    time.sleep(2)
    run.shot("place-window")
    key(VK["RET"])                                       # (the choice it opens on)
    time.sleep(2)
    for i in range(3):
        run.shot(f"unpacking-{i}")
        time.sleep(1)
    unpacked = wait_for(lambda: next((p for p in places if os.path.isfile(os.path.join(p, "game.gog"))), None), 180)
    time.sleep(4)
    run.shot("picker-after-unpacking")
    ini = os.path.join(home, "dsun.ini")
    said = open(ini, encoding="utf-8", errors="replace").read() if os.path.exists(ini) else ""
    print("dsun.ini after Pick installer:\n" + said, flush=True)
    good = unpacked and f"ds2={unpacked}".lower() in said.lower()
    print("the installer's game:", sorted(os.listdir(unpacked)) if unpacked else "FAIL: not there", flush=True)
    if not good:
        print("FAIL: the game isn't where it was asked for, or the program didn't remember it")
    kill_dsun()
    for p in places:
        shutil.rmtree(p, ignore_errors=True)
    if os.path.exists(ini):
        os.remove(ini)
    return bool(good)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--zip", required=True)
    ap.add_argument("--sl-dir", required=True)
    ap.add_argument("--rav-dir", required=True)
    ap.add_argument("--installer", help="GOG's installer of Wake of the Ravager, for the picker's Pick installer")
    ap.add_argument("--mod", required=True)
    ap.add_argument("--mod-zip", help="the mod's release zip, as a player downloads it (else --mod's folder is copied)")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    run = Run(out)
    zip_path = os.path.abspath(a.zip)
    bigger_screen()
    w, h = user32.GetSystemMetrics(0), user32.GetSystemMetrics(1)
    print(f"screen {w}x{h}", flush=True)
    gog = "C:\\GOG Games"
    sl_gog = os.path.join(gog, "Dark Sun Shattered Lands")
    rav_gog = os.path.join(gog, "Dark Sun Wake of the Ravager")
    games = "C:\\Games"
    try:
        # Shattered Lands where GOG puts it; Wake of the Ravager elsewhere for now (step 3)
        os.makedirs(gog, exist_ok=True)
        shutil.move(os.path.abspath(a.sl_dir), sl_gog)
        rav_away = os.path.abspath(a.rav_dir)
        # (the runner's own terminal out of the pictures)
        for hwnd, t, c, p, pid, f in windows():
            if p.lower() in ("windowsterminal.exe", "cmd.exe", "powershell.exe", "pwsh.exe", "conhost.exe"):
                user32.ShowWindow(hwnd, 6)  # SW_MINIMIZE
        # 1. The zip in Downloads
        close_explorer_windows()
        subprocess.Popen(["explorer.exe", "/select,", zip_path])
        ex = wait_for(lambda: find(cls="CabinetWClass"), 30)
        time.sleep(3)
        front(ex)
        move(w - 30, h // 2)
        time.sleep(1)
        run.shot("zip-in-downloads")
        # (the zip, the list's one row: 271, 207 from the window's corner at 1024x768)
        right_click(ex[5][0] + 271, ex[5][1] + 207)
        time.sleep(2)
        run.shot("zip-menu")
        key(VK["ESC"])
        time.sleep(0.5)
        key(VK["ESC"])
        if not extract_with_wizard(run, zip_path, games, "1"):
            return 1
        home = os.path.join(games, "darksun-recompiled")
        dsun = os.path.join(home, "dsun.exe")
        if not os.path.exists(dsun):
            print("FAIL: no", dsun)
            return 1
        # 2. The folder, and dsun.exe opened as a double-click opens it
        close_explorer_windows()
        subprocess.Popen(["explorer.exe", "/select,", dsun])
        ex = wait_for(lambda: find(cls="CabinetWClass", title="darksun-recompiled"), 30)
        time.sleep(3)
        front(ex)
        move(w - 30, h // 2)
        time.sleep(1)
        run.shot("program-folder")
        # (dsun, the list's third row, after the folders builder and obsidian-edition; the pointer then off the
        # window, no tooltip in the picture)
        click(ex[5][0] + 230, ex[5][1] + 235)
        move(w - 30, h // 2)
        time.sleep(1.5)
        run.shot("program-folder-selected")
        # (Explorer opens it, as a double-click does: Windows' check of a downloaded program runs
        # there; this script's own ShellExecute would wait on the answer)
        subprocess.Popen(["explorer.exe", dsun])
        # (SmartScreen's "Windows protected your PC" is a window of Explorer's with no title)
        def smartscreen():
            for hwnd, t, c, p, pid, f in windows():
                if p.lower() in ("explorer.exe", "smartscreen.exe") and not t and 400 < f[2] - f[0] < 700 and 350 < f[3] - f[1] < 650:
                    return (hwnd, t, c, p, pid, f)
            return None
        got = wait_for(lambda: picker_window() or smartscreen() or find(title="Security Warning"), 40)
        time.sleep(2)
        got = picker_window() or smartscreen() or find(title="Security Warning")
        move(w - 30, h // 2)
        run.shot("first-start")
        if got and smartscreen():
            f = got[5]
            print("smartscreen window", f, flush=True)
            # ("More info", the link under the text; then "Run anyway", left of "Don't run" at the bottom right)
            click(f[0] + 52, f[1] + 128)
            time.sleep(2)
            move(w - 30, h // 2)
            time.sleep(0.5)
            run.shot("smartscreen-more-info")
            move(f[0] + 353, f[1] + 456)
            time.sleep(1)
            run.shot("smartscreen-run-anyway-pointer")
            click(f[0] + 353, f[1] + 456)
        elif got and "security warning" in got[1].lower():
            front(got)
            run.shot("security-warning")
            key(VK["R"], VK["ALT"])
        if not wait_for(lambda: picker_window(), 15) and smartscreen():
            ss = smartscreen()
            run.shot("smartscreen-still-up")
            user32.PostMessageW(ss[0], 0x0010, 0, 0)
        if not wait_for(lambda: picker_window(), 30):
            run.shot("no-picker-yet")
            print("the shell's start brought no picker: started directly", flush=True)
            for hwnd, t, c, p, pid, f in windows():
                if p.lower() == "smartscreen.exe":
                    subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
            subprocess.Popen([dsun], cwd=home)
        pk = wait_for(lambda: picker_window(), 30)
        if not pk:
            run.shot("no-picker")
            print("FAIL: no picker")
            return 1
        # 3. Wake of the Ravager not found: its button, the folder window
        front(pk)
        move(pk[5][2] + 40, pk[5][3] - 40)
        time.sleep(1)
        run.shot("picker-ravager-not-found")
        digit(4)
        time.sleep(0.5)
        run.shot("picker-ravager-lit")
        key(VK["RET"])
        time.sleep(3)
        asks = not find(title="Browse For Folder")       # (a program from before Pick installer opens it at once)
        if asks:
            run.shot("not-found-box")
            front(picker_window())
            key(VK["RET"])
        wait_for(lambda: find(title="Browse For Folder"), 15)
        time.sleep(2)
        run.shot("folder-window")
        key(VK["ESC"])
        time.sleep(3)
        run.shot("after-folder-window")
        if asks and a.installer and not unpack_installer(run, os.path.abspath(a.installer), home):
            return 1
        kill_dsun()
        # 4. Both games in GOG's folders
        shutil.move(rav_away, rav_gog)
        ini = os.path.join(home, "dsun.ini")
        if os.path.exists(ini):
            print("dsun.ini:\n" + open(ini, encoding="utf-8", errors="replace").read(), flush=True)
        close_explorer_windows()
        p = subprocess.Popen([dsun], cwd=home)
        pk = wait_for(lambda: picker_window(), 30)
        front(pk)
        move(pk[5][2] + 40, pk[5][3] - 40)
        time.sleep(1)
        run.shot("picker-both-found")
        # (no title bar: the stone frame is dragged, at its left rail half way down)
        f0 = pk[5]
        drag(f0[0] + 25, (f0[1] + f0[3]) // 2, f0[0] - 175, (f0[1] + f0[3]) // 2 + 60)
        pk = picker_window() or pk
        print(f"picker dragged by its frame: {f0} -> {pk[5]}", flush=True)
        run.shot("picker-dragged")
        digit(3)
        time.sleep(0.5)
        run.shot("picker-sl-lit")
        key(VK["RET"])
        q = wait_for(lambda: picker_window(exclude=(pk[4],)) or picker_window(), 30)
        time.sleep(3)
        q = picker_window()
        front(q)
        run.shot("build-question")
        key(VK["RET"])
        t0 = time.time()
        game_seen = None
        i = 0
        while time.time() - t0 < 12 * 60:
            time.sleep(5)
            ws = [x for x in windows() if x[3].lower() == "dsun.exe"]
            game_seen = next((x for x in ws if "Shattered Lands" in x[1] and "Building" not in x[1]), None)
            if game_seen:
                break
            if int(time.time() - t0) // 30 > i:
                i = int(time.time() - t0) // 30
                run.shot(f"building-{i:02d}")
        print(f"build: {time.time() - t0:.0f} s, game window {game_seen[1] if game_seen else None!r}", flush=True)
        time.sleep(15)
        run.shot("game-started")
        if game_seen:
            g0 = game_seen[5]
            cx, cy = (g0[0] + g0[2]) // 2, (g0[1] + g0[3]) // 2
            drag(cx, cy, cx - 150, cy - 100, alt=True)
            g = next((x for x in windows() if x[0] == game_seen[0]), None)
            print(f"game window moved with Alt and a drag: {g0} -> {g[5] if g else None}", flush=True)
            run.shot("game-alt-dragged")
        kill_dsun()
        # 5. The Obsidian Edition: the zip extracted into the mod's folder
        close_explorer_windows()
        mod_home = None
        if a.mod_zip and os.path.exists(a.mod_zip):
            mzip = os.path.join(os.path.dirname(zip_path), os.path.basename(a.mod_zip))
            shutil.copy(a.mod_zip, mzip)
            if not extract_with_wizard(run, mzip, games, "5-mod"):
                return 1
            for root, dirs, files in os.walk(games):
                if "Start Obsidian Edition.bat" in files:
                    mod_home = root
                    break
        if not mod_home:
            mod_home = os.path.join(games, "Dark Sun Obsidian Edition")
            shutil.copytree(os.path.abspath(a.mod), mod_home)
        print("the mod's folder:", mod_home, flush=True)
        close_explorer_windows()
        subprocess.Popen(["explorer.exe", "/select,", os.path.join(mod_home, "Start Obsidian Edition.bat")])
        ex = wait_for(lambda: find(cls="CabinetWClass", title=os.path.basename(mod_home)), 30)
        time.sleep(3)
        front(ex)
        move(w - 30, h // 2)
        time.sleep(1)
        run.shot("mod-folder")
        if not extract_with_wizard(run, zip_path, mod_home, "6"):
            return 1
        close_explorer_windows()
        subprocess.Popen(["explorer.exe", "/select,", os.path.join(mod_home, "darksun-recompiled")])
        ex = wait_for(lambda: find(cls="CabinetWClass", title=os.path.basename(mod_home)), 30)
        time.sleep(3)
        front(ex)
        move(w - 30, h // 2)
        time.sleep(1)
        run.shot("mod-folder-with-program")
        mdsun = os.path.join(mod_home, "darksun-recompiled", "dsun.exe")
        mhome = os.path.dirname(mdsun)
        p = subprocess.Popen([mdsun], cwd=mhome)
        pk = wait_for(lambda: picker_window(), 30)
        front(pk)
        move(pk[5][2] + 40, pk[5][3] - 40)
        time.sleep(1)
        run.shot("mod-picker")
        digit(1)
        time.sleep(0.5)
        run.shot("mod-picker-lit")
        key(VK["RET"])
        t0 = time.time()
        i = 0
        answered = False
        while time.time() - t0 < 16 * 60:
            time.sleep(5)
            ws = [x for x in windows() if x[3].lower() == "dsun.exe"]
            ask = [x for x in ws if x[1] == "Dark Sun Recompiled"]
            if ask and not answered and time.time() - t0 > 8:
                time.sleep(3)
                front(ask[0])
                run.shot("mod-build-question")
                key(VK["RET"])
                answered = True
                continue
            if int(time.time() - t0) // 30 > i:
                i = int(time.time() - t0) // 30
                run.shot(f"mod-{i:02d}")
            if any("obsidian edition" in x[1].lower() for x in ws) and not any("building" in x[1].lower() for x in ws):
                break
        print(f"mod build and start: {time.time() - t0:.0f} s", flush=True)
        time.sleep(15)
        run.shot("mod-game-started")
        return 0
    finally:
        homes = ["C:\\Games\\darksun-recompiled"]
        for root, dirs, files in os.walk("C:\\Games"):
            if "dsun.exe" in files or "loader.log" in files:
                homes.append(root)
        for home in homes:
            for log in ("loader.log", "dsun.log", "build.log", "dsun.ini"):
                path = os.path.join(home, log)
                if os.path.exists(path):
                    with open(path, encoding="utf-8", errors="replace") as f:
                        print(f"{path}:\n" + f.read()[-3000:])
        kill_dsun()
        run.notes.close()


if __name__ == "__main__":
    sys.exit(main())
