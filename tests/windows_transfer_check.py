#!/usr/bin/env python3
"""windows_transfer_check.py: the picker's party transfer with the Obsidian Edition, as a player
uses it on Windows, on the runner's real desktop (SendInput and ImageGrab, as
windows_desktop_check.py). After windows_loader_play.py has built the mod's game (the Loader's own
copy of Shattered Lands' objects, which the transfer reads):

1. dsun.exe with no arguments: the picker, with both games and the mod known (dsun.ini). Its fifth
   button is "Transfer a party", the mod's Loader's (runtime/main.c, pick_and_start).
2. 5 and Return: the Loader's "Whose party?" file window (`python -m dsloader transfer`); the save's
   path typed in it, Return; the Loader's question (Yes, Return); its report window.
3. The report shut: the picker again (loader_transfer waits for the Loader).

The roster's names before and after (the mod's ravtransfer.same_named_in) and loader.log are printed;
the Loader-made objects file (RAVITEMS.GFF) is looked for.

    python tests/windows_transfer_check.py --dsun rel/darksun-recompiled/dsun.exe \\
        --mod mod/obsidian-edition --sl-dir game/ds1 --rav-dir game/ds2 \\
        --save mod/playtest/saves/trap-user/SAVE01.SAV --out out/transfer

OUT gets NN-<what>.png (the whole screen: the game's names and pictures, so only ever encrypted) and
windows.txt. Exit status 1 when a step's window never came or the roster didn't change. Windows only.
"""
import argparse
import ctypes
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from windows_desktop_check import (INPUT, INPUT_KEYBOARD, KEYBDINPUT, Run, _U, key, send, user32,  # noqa: E402
                                   wait_for, windows)

KEYEVENTF_UNICODE, KEYEVENTF_KEYUP = 0x0004, 0x0002
VK = {"RET": 0x0D, "5": 0x35}
WHOSE = "Whose party?"
TAKE = "Take the party to Wake of the Ravager"


def type_text(text):
    for ch in text:
        down = INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(0, ord(ch), KEYEVENTF_UNICODE, 0, 0)))
        up = INPUT(INPUT_KEYBOARD, _U(ki=KEYBDINPUT(0, ord(ch), KEYEVENTF_UNICODE | KEYEVENTF_KEYUP, 0, 0)))
        send(down, up)
        time.sleep(0.02)


def titled(start):
    for hwnd, title, proc, pid, rect in windows():
        if title.startswith(start):
            return hwnd, title, proc, pid, rect
    return None


def take_window(report):
    """The Loader's question (one of Windows' own message boxes) or its REPORT (a window of text). Between them, and
    before the question, a small window of the same title says that it is at work (3.0.1)."""
    for hwnd, title, proc, pid, rect in windows():
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(hwnd, name, 64)
        if title.startswith(TAKE) and (name.value != "#32770" and rect[3] >= 200 if report else name.value == "#32770"):
            return hwnd, title, proc, pid, rect
    return None


def picker_window(exclude=()):
    for hwnd, title, proc, pid, rect in windows():
        if proc.lower() == "dsun.exe" and pid not in exclude and rect[2] >= 400:
            return hwnd, title, proc, pid, rect
    return None


def front(hwnd):
    user32.ShowWindow(hwnd, 5)
    user32.SetForegroundWindow(hwnd)
    time.sleep(1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dsun", required=True)
    ap.add_argument("--mod", required=True)
    ap.add_argument("--sl-dir", required=True)
    ap.add_argument("--rav-dir", required=True)
    ap.add_argument("--save", required=True, help="a Shattered Lands save whose party goes across")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    dsun = os.path.abspath(a.dsun)
    home = os.path.dirname(dsun)
    sl, rav, mod = os.path.abspath(a.sl_dir), os.path.abspath(a.rav_dir), os.path.abspath(a.mod)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    run = Run(out)
    # The save in a folder of its own (the game's folder keeps the scenario's save), its path short
    save = os.path.join(out, "party", "SAVE01.SAV")
    os.makedirs(os.path.dirname(save), exist_ok=True)
    shutil.copy2(a.save, save)
    with open(os.path.join(home, "dsun.ini"), "a", encoding="utf-8") as f:
        f.write(f"ds1={sl}\nds2={rav}\nmod={mod}\n")
    sys.path.insert(0, mod)
    from dsloader import launch, ravtransfer
    roster = os.path.join(rav, "CHARSAVE.GFF")
    before = os.path.getmtime(roster) if os.path.exists(roster) else None
    print(f"the save: {a.save}; the roster {roster} {'there' if before else 'NOT there'}", flush=True)
    print(f"the party's names already in the roster before: {ravtransfer.same_named_in(save, rav)}", flush=True)
    ravitems = os.path.join(launch.DOS_DIR, "RAVITEMS.GFF")
    had_items = os.path.exists(ravitems)
    procs = []
    status = 1
    try:
        picker = subprocess.Popen([dsun], cwd=home)
        procs.append(picker)
        got = wait_for(lambda: picker_window(), 20)
        if not got:
            run.shot("no-picker")
            print("FAIL: no picker window")
            return 1
        front(got[0])
        run.shot("picker")
        key(VK["5"])
        time.sleep(1)
        run.shot("picker-transfer-lit")
        key(VK["RET"])
        dialog = wait_for(lambda: titled(WHOSE), 60)
        time.sleep(2)
        run.shot("whose-party")
        if not dialog:
            print("FAIL: the Loader's 'Whose party?' window never came (see loader.log)")
            return 1
        print(f"the file window {dialog[1]!r}, {dialog[2]} pid {dialog[3]}", flush=True)
        front(dialog[0])
        type_text(save)
        time.sleep(1)
        run.shot("whose-party-typed")
        key(VK["RET"])
        ask = wait_for(lambda: take_window(False), 60)
        time.sleep(1)
        run.shot("question")
        if not ask:
            print("FAIL: no question after the save was chosen")
            return 1
        front(ask[0])
        key(VK["RET"])  # (Yes: the button the box starts on)
        report = wait_for(lambda: take_window(True), 120)
        time.sleep(3)
        if report:
            front(report[0])
        run.shot("report")
        if not report:
            print("FAIL: no report window after Yes")
            return 1
        after = os.path.getmtime(roster) if os.path.exists(roster) else None
        names = ravtransfer.same_named_in(save, rav)
        print(f"the roster written: {after is not None and after != before}; the party's names in it now: {names}", flush=True)
        print(f"RAVITEMS.GFF (the Loader-made objects): {'there' if os.path.exists(ravitems) else 'NOT there'}"
              f"{' (already before)' if had_items else ''}", flush=True)
        user32.PostMessageW(report[0], 0x0010, 0, 0)  # WM_CLOSE: the report shut
        back = wait_for(lambda: picker_window(), 30)
        time.sleep(2)
        if back:
            front(back[0])
        run.shot("picker-again")
        if not back:
            print("FAIL: the picker never came back after the report")
            return 1
        if not names or after == before:
            print("FAIL: the roster didn't change")
            return 1
        print("PASS: the picker's transfer took the party across through the Loader and came back")
        status = 0
        return status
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
