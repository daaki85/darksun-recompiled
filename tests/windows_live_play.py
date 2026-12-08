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
        for p in names[::2]:  # (two frames a second; shown at twice that: a fight's minute in 30 s)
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
        for step in a.steps.split():
            name, _, arg = step.partition(":")
            user32.SetForegroundWindow(hwnd)
            log(f"step {step}")
            if name == "fight":
                for _ in range(5):  # (the ambush's speech: five clicks on it start the fight)
                    g.click(*g.guest(160, 30))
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
                for _ in range(2):  # (the arrow, the sword, the eye)
                    g.click(*g.wide(960, 900), right=True)
                    time.sleep(0.6)
                g.click(*g.wide(x, y))
                time.sleep(10)
                g.click(*g.wide(960, 900), right=True)
                time.sleep(0.6)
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
                g.click(*g.guest(*(int(v) for v in arg.split(","))))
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
        log("steps done; the game still running")
        return 0
    finally:
        if g:
            g.stop = True
            time.sleep(0.5)
            log(f"{g.n} frames recorded")
        for f in sorted(glob.glob(os.path.join(sl, "SAV*.SAV"))):
            n = os.path.basename(f)
            if saves_before.get(n) != os.path.getmtime(f):
                log(f"save written: {n} ({os.path.getsize(f)} bytes)")
        for name in ("loader.log", "dsun.log"):
            p = os.path.join(home, name)
            if os.path.exists(p):
                shutil.copy2(p, os.path.join(out, name))
                with open(p, encoding="utf-8", errors="replace") as f:
                    lines = f.read().splitlines()
                for pat in ("Traceback", "Error", "warning", "no function at", "unhandled", "fatal", "twice"):
                    hits = [l for l in lines if pat in l]
                    if hits:
                        log(f"{name}: {len(hits)} line(s) with {pat!r}, the last: {hits[-1][:240]}")
        for hwnd_, title_, proc, pid, rect_ in windows():
            if proc.lower() in ("dsun.exe", "python.exe", "pythonw.exe", "py.exe") and pid != os.getpid():
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
        notes.close()


if __name__ == "__main__":
    sys.exit(main())
