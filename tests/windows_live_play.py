#!/usr/bin/env python3
"""windows_live_play.py: a longer stretch of Shattered Lands played on Windows as a player plays it:
the release's dsun.exe started with no arguments (the picker), the Obsidian Edition launched through
the Loader, the game in a real 960x540 window on the runner's desktop, and keys and clicks sent with
SendInput while the screen is watched (PIL's ImageGrab), so a fight's turns are taken as they come:

- the combat log panel shown at the bottom right: a member's turn may be waiting, so Tab (the nearest
  foe) and Return (attack it);
- the panel put away in a fight: a window is up (a member's END menu takes E for END TURN; the game's
  menu, which Tab brings outside a member's turn, and other screens take Escape).

The panel is told by its well's colour (the mod's own blue-grey), never by the game's pictures, so
nothing of the game's art is kept in this repository. Every step is recorded, a picture of the window
about four times a second (out/frames, the game's pictures: only ever encrypted), and GIFs of the
spans asked for are made from them.

    python tests/windows_live_play.py --dsun rel/darksun-recompiled/dsun.exe --mod mod/obsidian-edition \\
        --sl-dir game/ds1 --save mod/playtest/saves/fountain-user --steps "fight detail gif:fight" --out out/live

STEPS, done in order after the save is loaded (space-separated): fight[:SECONDS] (the fight a save
starts on loading, its speech clicked away first: fountain-user), turns[:SECONDS] (a fight already on),
detail (the panel's level chip clicked: Short -> Detail), large (its + clicked: expanded),
quicksave (F5), inventory (I, each portrait, Escape), walk (the party walked about the wide map),
edges (the pointer held at each edge of the window, the map scrolling), wheel (the map zoomed in and out),
rest:X,Y (the eye on a fire ring at X,Y of the 1920x1080 picture and a click: a rest), wait:SECONDS, key:NAME,
type:TEXT, loads (the save files listed), click:X,Y (the game's 320x200), wide:X,Y (the 1920x1080 picture), gif:NAME (the frames since the last
gif: step as NAME.gif). Windows only.
"""
import argparse
import ctypes
import glob
import os
import shutil
import subprocess
import sys
import threading
import time

import numpy as np
from PIL import Image, ImageGrab

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from windows_desktop_check import (INPUT, INPUT_MOUSE, MOUSEINPUT, _U, dsun_window, key as _key, move,  # noqa: E402
                                   send, user32, wait_for, windows)

MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP = 0x0002, 0x0004
MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP = 0x0008, 0x0010
VK = {"ESC": 0x1B, "RET": 0x0D, "TAB": 0x09, "SPC": 0x20, "1": 0x31, "2": 0x32, "3": 0x33, "4": 0x34,
      "F1": 0x70, "F2": 0x71, "F5": 0x74, "F9": 0x78, "F10": 0x79, "END": 0x23, "BACK": 0x08}
VK.update({c: ord(c) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"})


def key(name, hold=0.08):
    _key(VK[name], hold)


class Game:
    """The game's window on the screen, its pictures and its input."""

    def __init__(self, hwnd, rect, out, narrow=False):
        self.hwnd = hwnd
        self.narrow = narrow  # (the wide view off: the game's own 4:3 picture fills the window)
        self.x, self.y, self.w, self.h = rect
        self.scale = min(self.w / 1920, self.h / 1080)
        self.ox = self.x + (self.w - 1920 * self.scale) / 2
        self.oy = self.y + (self.h - 1080 * self.scale) / 2
        self.frames = os.path.join(out, "frames")
        os.makedirs(self.frames, exist_ok=True)
        self.n = 0
        self.lock = threading.Lock()
        self.last = None
        self.gif_from = 0
        self.stop = False
        self.thread = threading.Thread(target=self._record, daemon=True)
        self.thread.start()

    def grab(self):
        return ImageGrab.grab(bbox=(self.x, self.y, self.x + self.w, self.y + self.h), all_screens=True).convert("RGB")

    def _record(self):  # (a picture of the window four times a second, the whole run)
        while not self.stop:
            t = time.time()
            try:
                im = self.grab()
            except OSError:
                time.sleep(0.25)
                continue
            with self.lock:
                self.last = im
                im.save(os.path.join(self.frames, f"f{self.n:05d}.png"))
                self.n += 1
            time.sleep(max(0.0, 0.25 - (time.time() - t)))

    def now(self):
        with self.lock:
            return self.last

    def wide(self, px, py):  # a point of the 1920x1080 picture on the screen
        return self.ox + px * self.scale, self.oy + py * self.scale

    def guest(self, gx, gy):  # the game's 320x200 point (5x at (160, 40) of the 1920x1080 picture)
        if self.narrow:
            return self.x + (gx + 0.5) * self.w / 320, self.y + (gy + 0.5) * self.h / 200
        return self.wide(160 + 5 * gx, 40 + 5 * gy)

    def rel(self, dx, dy, step=8):  # (relative moves, as a mouse sends them: DOSBox-X holds the pointer)
        while dx or dy:
            sx = max(-step, min(step, dx))
            sy = max(-step, min(step, dy))
            send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(sx, sy, 0, 0x0001, 0, 0))))
            dx -= sx
            dy -= sy
            time.sleep(0.004)

    def pin(self):  # the game's pointer to its top left corner
        self.rel(-1600, -1000, 40)
        time.sleep(0.4)

    def calibrate(self):
        """Mouse units a game pixel, read from the pointer's move in two pictures (DOSBox-X)."""
        self.pin()
        a = np.asarray(self.grab()).astype(int)
        self.rel(160, 100)
        time.sleep(0.6)
        b = np.asarray(self.grab()).astype(int)
        d = np.abs(a - b).sum(axis=2) > 40
        d[: int(self.h * 0.12), : int(self.w * 0.08)] = False  # (where it was)
        ys, xs = np.nonzero(d)
        if len(xs) < 5:
            self.fx = self.fy = None
            return None
        gx, gy = xs.min() * 320 / self.w, ys.min() * 200 / self.h
        self.fx, self.fy = 160 / max(gx, 1), 100 / max(gy, 1)
        return gx, gy, self.fx, self.fy

    def press(self, right=False):
        down, up = (MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP) if right else (MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP)
        send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, down, 0, 0))))
        time.sleep(0.12)
        send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, up, 0, 0))))

    def gclick(self, gx, gy, right=False):  # a click at the game's point, either engine
        if getattr(self, "relative", False):
            self.pin()
            self.rel(round(gx * self.fx), round(gy * self.fy))
            time.sleep(0.3)
            self.press(right)
        else:
            self.click(*self.guest(gx, gy), right=right)

    def click(self, sx, sy, right=False):
        move(sx, sy)
        time.sleep(0.15)
        down, up = (MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP) if right else (MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP)
        send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, down, 0, 0))))
        time.sleep(0.12)
        send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 0, up, 0, 0))))

    def panel(self):
        """The combat log panel shown (docked or expanded), by its well's blue-grey at the bottom right."""
        im = self.now()
        if im is None:
            return False
        a = np.asarray(im.resize((960, 540))).astype(int)
        r = a[385:530, 525:925]
        well = ((r[..., 2] - r[..., 0] > 8) & (r[..., 0] < 75) & (r[..., 2] > 40) & (r[..., 2] < 110)).mean()
        return well > 0.6

    def gif(self, name, out, width=960, delay=250):
        with self.lock:
            last = self.n
        names = [os.path.join(self.frames, f"f{i:05d}.png") for i in range(self.gif_from, last)]
        self.gif_from = last
        frames = []
        step = max(2, len(names) // 240)  # (two frames a second, at most 240: a long stretch sped up)
        for p in names[::step]:  # (shown at twice that: a fight's minute in 30 s)
            im = Image.open(p).convert("RGB")
            if im.width != width:
                im = im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)
            frames.append(im.quantize(colors=255, method=Image.Quantize.MEDIANCUT))
        if frames:
            path = os.path.join(out, f"{name}.gif")
            frames[0].save(path, save_all=True, append_images=frames[1:], duration=delay, loop=0, optimize=True)
            print(f"gif {name}.gif: {len(frames)} frames, {os.path.getsize(path) // 1024} KB", flush=True)


def turns(g, seconds, log):
    """Take the party's turns for SECONDS: Tab + Return while the panel shows, E then Escape while it's away."""
    end = time.time() + seconds
    counts = {"attack": 0, "E": 0, "ESC": 0}
    while time.time() < end:
        user32.SetForegroundWindow(g.hwnd)
        time.sleep(0.6)
        if g.panel():
            key("TAB")
            time.sleep(0.6)
            key("RET")
            counts["attack"] += 1
            time.sleep(2.0)
        else:
            key("E")  # (a member's END menu: END TURN)
            counts["E"] += 1
            time.sleep(1.5)
            if not g.panel():
                key("ESC")  # (the game's menu, the Effects screen: a window up, so Escape only shuts it)
                counts["ESC"] += 1
                time.sleep(1.2)
    log(f"turns for {seconds} s: Tab+Return {counts['attack']} times, E {counts['E']}, Escape {counts['ESC']}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dsun", required=True)
    ap.add_argument("--mod", required=True)
    ap.add_argument("--sl-dir", required=True)
    ap.add_argument("--save", required=True)
    ap.add_argument("--steps", required=True)
    ap.add_argument("--settings", default="")
    ap.add_argument("--out", required=True)
    ap.add_argument("--engine", default="recompiled", choices=("recompiled", "dosbox-x"),
                    help="dosbox-x: the Loader started as Start Obsidian Edition.bat starts it, the game in the DOSBox-X in the mod's dosbox-x folder")
    a = ap.parse_args()
    dsun = os.path.abspath(a.dsun)
    home = os.path.dirname(dsun)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    sl = os.path.abspath(a.sl_dir)
    started = time.time()
    notes = open(os.path.join(out, "steps.txt"), "w", encoding="utf-8")

    def log(text):
        line = f"{time.time() - started:7.1f}s {text}"
        print(line, flush=True)
        notes.write(line + "\n")
        notes.flush()

    for f in glob.glob(os.path.join(a.save, "*")):
        if os.path.isfile(f):
            shutil.copy2(f, sl)
    saves_before = {os.path.basename(f): os.path.getmtime(f) for f in glob.glob(os.path.join(sl, "SAV*.SAV"))}
    with open(os.path.join(home, "dsun.ini"), "a", encoding="utf-8") as f:
        f.write(f"ds1={sl}\nmod={os.path.abspath(a.mod)}\n")
    sys.path.insert(0, os.path.abspath(a.mod))
    from dsloader import launch
    launch.update_settings({"game_dir": sl, launch.WIDE_SETTING: "960x540"})
    import json
    if a.settings:
        launch.update_settings(json.loads(a.settings))
        log(f"the Loader's settings: {a.settings}")
    g = None
    if a.engine == "dosbox-x":
        launch.update_settings({"engine": "dosbox-x", "window_scale": 2})
        return play_dosboxx(a, sl, out, log, saves_before, launch)
    try:
        picker = subprocess.Popen([dsun], cwd=home)
        got = wait_for(lambda: dsun_window(), 30)
        if not got:
            log("FAIL: no picker window")
            return 1
        user32.SetForegroundWindow(got[0])
        time.sleep(1)
        key("1")
        time.sleep(0.3)
        key("RET")
        game = wait_for(lambda: dsun_window(exclude=(picker.pid,)), 120)
        if not game:
            log("FAIL: no game window after Launch")
            return 1
        hwnd, title, gpid, rect = game
        log(f"game window {title!r} pid {gpid} {rect}")
        narrow = bool(a.settings) and json.loads(a.settings).get(launch.WIDE_VIEW_SETTING) is False
        g = Game(hwnd, rect, out, narrow)
        user32.SetForegroundWindow(hwnd)
        move(*g.wide(960, 540))
        time.sleep(4)
        for _ in range(5):
            key("ESC")
            time.sleep(3)
        g.click(*g.guest(160, 106))
        time.sleep(8)
        g.click(*g.guest(130, 67))
        time.sleep(4)
        g.click(*g.guest(250, 48))
        time.sleep(30)
        log("loaded")
        rc = run_steps(g, a, sl, hwnd, gpid, out, log)
        if rc is not None:
            return rc
        log("steps done; the game still running")
        return 0
    finally:
        finish(g, sl, home, out, log, saves_before, notes)


def run_steps(g, a, sl, hwnd, gpid, out, log):
    if True:
        for step in a.steps.split():
            name, _, arg = step.partition(":")
            user32.SetForegroundWindow(hwnd)
            log(f"step {step}")
            if name == "fight":
                for _ in range(5):  # (the ambush's speech: five clicks on it start the fight)
                    g.gclick(160, 30)
                    time.sleep(3)
                move(*g.wide(960, 300))
                turns(g, int(arg or 150), log)
            elif name == "turns":
                turns(g, int(arg or 60), log)
            elif name in ("detail", "large"):  # (the panel's level chip, its +: docked, at the header's y)
                for _ in range(40):
                    if g.panel():
                        break
                    time.sleep(0.5)
                g.click(*g.wide(1700 if name == "detail" else 1870, 724))
                time.sleep(0.5)
                move(*g.wide(960, 300))
                log(f"{name}: clicked with the panel {'shown' if g.panel() else 'away'}")
            elif name == "quicksave":
                key("F5")
                time.sleep(4)
            elif name == "inventory":
                key("I")
                time.sleep(4)
                for py in (360, 555, 745, 165):
                    g.click(*g.wide(138, py))
                    time.sleep(3)
                key("ESC")
                time.sleep(3)
            elif name == "walk":
                for px, py in ((1300, 700), (700, 750), (900, 350), (1250, 450), (960, 560)):
                    g.click(*g.wide(px, py))
                    time.sleep(5)
            elif name == "edges":
                for px, py in ((960, 2), (1917, 540), (960, 1077), (2, 540)):
                    move(*g.wide(px, py))
                    time.sleep(4)
                move(*g.wide(960, 540))
                time.sleep(2)
            elif name == "wheel":
                for d in (1, 1, 1, 1, -1, -1, -1, -1, -1):
                    move(*g.wide(960, 540))
                    send(INPUT(INPUT_MOUSE, _U(mi=MOUSEINPUT(0, 0, 120 * d & 0xFFFFFFFF, 0x0800, 0, 0))))
                    time.sleep(1.5)
            elif name == "rest":
                x, y = (int(v) for v in arg.split(","))
                for _ in range(2):  # (the arrow, the sword, the eye; right-clicks on bare floor, the sand left of the fire room in the Windows view)
                    g.click(*g.wide(1160, 540), right=True)
                    time.sleep(0.6)
                g.click(*g.wide(x, y))
                time.sleep(10)
                g.click(*g.wide(1160, 540), right=True)
                time.sleep(0.6)
            elif name == "findtext":  # (TEXT's bytes in the game's memory, by the Loader's find-text, with context)
                r = subprocess.run([sys.executable, "-m", "dsloader", "find-text", arg, "--pid", str(gpid),
                                    "--case-sensitive", "--context", "24"], cwd=os.path.abspath(a.mod),
                                   capture_output=True, text=True, timeout=60)
                for line in (r.stdout + r.stderr).splitlines()[:40]:
                    log("  " + line)
            elif name == "wait":
                time.sleep(float(arg))
            elif name == "key":
                key(arg)
                time.sleep(1)
            elif name == "type":  # (letters and digits, as a save's name)
                for c in arg.upper():
                    key(c)
                    time.sleep(0.15)
                time.sleep(0.5)
            elif name == "loads":  # (the saves on the disk now, with their times)
                for f in sorted(glob.glob(os.path.join(sl, "SAV*.SAV"))):
                    log(f"  {os.path.basename(f)} {os.path.getsize(f)} bytes, {time.strftime('%H:%M:%S', time.localtime(os.path.getmtime(f)))}")
            elif name == "click":
                g.gclick(*(int(v) for v in arg.split(",")))
                time.sleep(1)
            elif name == "wide":
                g.click(*g.wide(*(int(v) for v in arg.split(","))))
                time.sleep(1)
            elif name == "gif":
                g.gif(arg, out)
            else:
                log(f"unknown step {step}")
            alive = any(pid == gpid for _, _, _, pid, _ in windows())
            if not alive:
                log(f"FAIL: the game's window is gone after {step}")
                return 1
    return None


def finish(g, sl, home, out, log, saves_before, notes):
    if g:
        g.stop = True
        time.sleep(0.5)
        log(f"{g.n} frames recorded")
    for f in sorted(glob.glob(os.path.join(sl, "SAV*.SAV"))):
        n = os.path.basename(f)
        if saves_before.get(n) != os.path.getmtime(f):
            log(f"save written: {n} ({os.path.getsize(f)} bytes)")
    for p in (os.path.join(home, "loader.log"), os.path.join(home, "dsun.log")) + tuple(glob.glob(os.path.join(home, "dosbox-x", "*.log"))):
        if os.path.exists(p):
            name = os.path.basename(p)
            shutil.copy2(p, os.path.join(out, name))
            with open(p, encoding="utf-8", errors="replace") as f:
                lines = f.read().splitlines()
            for pat in ("Traceback", "Error", "warning", "no function at", "unhandled", "fatal", "twice"):
                hits = [l for l in lines if pat in l]
                if hits:
                    log(f"{name}: {len(hits)} line(s) with {pat!r}, the last: {hits[-1][:240]}")
    for hwnd_, title_, proc, pid, rect_ in windows():
        if proc.lower() in ("dsun.exe", "dosbox-x.exe", "python.exe", "pythonw.exe", "py.exe") and pid != os.getpid():
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
    if notes:
        notes.close()


def play_dosboxx(a, sl, out, log, saves_before, launch):
    """The mod on DOSBox-X: the Loader started as the .bat starts it (pythonw -m dsloader launch), the
    game in the DOSBox-X of the mod's dosbox-x folder; clicks by relative moves (DOSBox-X holds the
    pointer once clicked), calibrated from the pointer's move in two pictures."""
    mod = os.path.abspath(a.mod)
    g = None
    try:
        loader = subprocess.Popen([sys.executable, "-m", "dsloader", "launch", "--game-dir", sl], cwd=mod,
                                  stdout=open(os.path.join(out, "loader-stdout.txt"), "w"), stderr=subprocess.STDOUT)

        def dbx():
            for hwnd, title, proc, pid, rect in windows():
                if proc.lower() == "dosbox-x.exe" and rect[2] >= 400:
                    return hwnd, title, pid, rect
            return None
        game = wait_for(dbx, 120)
        if not game:
            log("FAIL: no DOSBox-X window")
            return 1
        hwnd, title, gpid, rect = game
        log(f"DOSBox-X window {title!r} pid {gpid} {rect}")
        time.sleep(4)
        for h, t, proc, pid, r in windows():  # (the Loader's own window, which opens over the game's: put aside)
            if proc.lower() in ("python.exe", "pythonw.exe") and pid != os.getpid():
                log(f"the Loader's window {t!r} {r}: minimised")
                user32.ShowWindow(h, 6)
        time.sleep(1)
        game = dbx() or game
        hwnd, title, gpid, rect = game
        g = Game(hwnd, rect, out, narrow=True)
        g.relative = True
        user32.SetForegroundWindow(hwnd)
        time.sleep(3)
        g.click(*g.guest(160, 100))  # (the click that hands DOSBox-X the mouse; the intro takes it)
        time.sleep(2)
        for _ in range(5):
            key("ESC")
            time.sleep(3)
        got = g.calibrate()
        log(f"the pointer's calibration: {got}")
        if not got:
            log("FAIL: the game's pointer not found to calibrate")
            return 1
        g.gclick(160, 106)
        time.sleep(8)
        g.gclick(130, 67)
        time.sleep(4)
        g.gclick(250, 48)
        time.sleep(30)
        log("loaded")
        rc = run_steps(g, a, sl, hwnd, gpid, out, log)
        if rc is not None:
            return rc
        log("steps done; the game still running")
        return 0
    finally:
        finish(g, sl, launch.HERE, out, log, saves_before, None)
        try:
            loader.kill()
        except Exception:
            pass


if __name__ == "__main__":
    sys.exit(main())
