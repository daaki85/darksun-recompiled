#!/usr/bin/env python3
"""windows_loader_play.py: a game played through the Obsidian Edition's Loader, as a player's
"Play" starts it on Windows, with Dark Sun Recompiled as the engine, and scripted.

The Loader's own code does everything a player's start does (its copies of the game, the sequel's
widened sheets, the environment with DS_WIDE_SHEETS and DS_WIDE_ITEMS, the dice log attached to the
running program, publishing the party and item files the wide inventory reads). The only change is
to the program's command line (launch.recompiled_command): --headless, --seconds, --input and
--shots are added, so the run needs nobody at the keyboard and leaves a picture each second.

    python tests/windows_loader_play.py --game ravager --mod MOD/obsidian-edition \\
        --sl-dir game/ds1 --rav-dir game/ds2 --dsun rel/darksun-recompiled/dsun.exe \\
        --save MOD/playtest/saves/ravager-after-ambush --input "6:key=LSHIFT/500 ..." \\
        --seconds 90 --out out/ravager

OUT gets shots/ (the program's), dsun.log, play.log, party.txt (the Loader's party file decoded:
each member's class line, kits and claw/bite THAC0) and party.bin. Nothing in OUT but party.txt,
the logs' [wide-sheet] lines and the exit lines may go anywhere public: the pictures are the game's.
Exit status 1 when the program never read the Loader's party file, or the Loader never wrote it.
"""
import argparse
import glob
import os
import shutil
import struct
import sys
import time


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", choices=("sl", "ravager"), required=True)
    ap.add_argument("--mod", required=True, help="the mod's obsidian-edition folder")
    ap.add_argument("--sl-dir", required=True)
    ap.add_argument("--rav-dir", required=True)
    ap.add_argument("--dsun", required=True, help="the release's dsun.exe")
    ap.add_argument("--save", help="a playtest save folder: its files are copied into the game's folder")
    ap.add_argument("--input", default="")
    ap.add_argument("--seconds", type=int, default=90)
    ap.add_argument("--out", required=True)
    ap.add_argument("--no-party-check", action="store_true", help="a run that never opens the inventory: no FAIL for the party file unread")
    ap.add_argument("--settings", default="", help="the Loader's settings for the run, as JSON (its Options tab's choices)")
    a = ap.parse_args()

    mod = os.path.abspath(a.mod)
    sl, rav = os.path.abspath(a.sl_dir), os.path.abspath(a.rav_dir)
    dsun = os.path.abspath(a.dsun)
    out = os.path.abspath(a.out)
    shots = os.path.join(out, "shots")
    os.makedirs(shots, exist_ok=True)
    target = rav if a.game == "ravager" else sl

    if a.save:
        for f in glob.glob(os.path.join(a.save, "*")):
            if os.path.isfile(f):
                shutil.copy2(f, target)
                print(f"save file {os.path.basename(f)} -> {target}")
        for f in glob.glob(os.path.join(target, "*.42H")):  # (the sequel's old widened copies)
            os.remove(f)

    sys.path.insert(0, mod)
    sys.modules["tkinter"] = None  # (the Loader's message boxes: printed instead, nobody here to shut one)
    from dsloader import launch, widesheet, __main__ as cli

    launch.update_settings({"game_dir": sl, "recompiled": dsun})
    if a.settings:
        import json
        launch.update_settings(json.loads(a.settings))
        print(f"the Loader's settings for the run: {a.settings}")
    saves_before = {os.path.basename(f): os.path.getmtime(f) for f in glob.glob(os.path.join(target, "SAV*.SAV"))}
    launch.RECOMPILED_NOW = dsun
    original = launch.recompiled_command

    # 1. The build a player's first start makes (the build question's Build it), through the Loader.
    def build_command(program, game_dir, build_only=False):
        return original(program, game_dir, True) + ["--headless"]
    launch.recompiled_command = build_command
    t = time.time()
    proc, problem = launch.launch(target, "windows_loader_play build", build_only=True)
    proc.wait()
    launch.release_game()
    print(f"built through the Loader in {time.time() - t:.0f} s, exit {proc.returncode}"
          + (f" ({problem})" if problem else ""))
    log = os.path.join(os.path.dirname(dsun), "dsun.log")
    if os.path.exists(log):
        shutil.copy2(log, os.path.join(out, "build.log"))
    if proc.returncode != 0:
        return 1

    # 2. The game, as Play starts it, with the scripted input.
    def play_command(program, game_dir, build_only=False):
        cmd = original(program, game_dir, build_only) + ["--headless", "--seconds", str(a.seconds), "--shots", shots]
        return cmd + (["--input", a.input] if a.input else [])
    launch.recompiled_command = play_command
    kept = {}
    publish = widesheet.publish

    def keep(log_):  # (the party file as the Loader last wrote it, before its folder goes)
        publish(log_)
        if widesheet._session is not None:
            path = os.path.join(widesheet._session.name, "party")
            try:
                with open(path, "rb") as f:
                    kept["party"] = f.read()
            except OSError:
                pass
    widesheet.publish = keep
    played = {}
    started = launch.launch

    def launch_kept(*args, **kwargs):  # (the game's process kept: its exit code is the run's too, #187)
        proc, problem = started(*args, **kwargs)
        played["proc"] = proc
        return proc, problem
    launch.launch = launch_kept
    argv = ["play", "--recompiled", dsun] + (["--ravager", rav] if a.game == "ravager" else ["--game-dir", sl])
    t = time.time()
    cli.main(argv)
    print(f"played through the Loader for {time.time() - t:.0f} s")
    game = played.get("proc")
    if game is not None and game.poll() is None:
        try:
            game.wait(timeout=60)
        except Exception:  # (subprocess.TimeoutExpired: still running, said below)
            pass
    game_exit = None if game is None else game.poll()
    print(f"the game's exit code: {game_exit}")

    for name, src in (("dsun.log", log), ("play.log", os.path.join(mod, "play.log"))):
        if os.path.exists(src):
            shutil.copy2(src, os.path.join(out, name))
    lines = []
    if os.path.exists(os.path.join(out, "dsun.log")):
        with open(os.path.join(out, "dsun.log"), encoding="utf-8", errors="replace") as f:
            lines = f.read().splitlines()
    sheet_lines = [l for l in lines if "[wide-sheet]" in l]
    print("\n".join(["dsun.log's [wide-sheet] lines:"] + (sheet_lines or ["  (none)"])))
    crashed = False
    for pat in ("no function at", "unhandled", "fatal:", "Stack overflow"):
        n = sum(pat in l for l in lines)
        if n:
            print(f"dsun.log: {n} x {pat!r}")
            crashed = crashed or pat != "unhandled"   # (a missing function, a fatal error, an overflow: the run failed)

    for pat in ("warning", "WARN", "[wide]", "dispatch miss", "no room"):
        hits = [l for l in lines if pat in l]
        if hits:
            print(f"dsun.log: {len(hits)} line(s) with {pat!r}, the first: {hits[0][:200]}")
    # The saves the run wrote (quick saves SAVQ01-05, autosaves SAVQ06-10, the window's SAVEnn)
    for f in sorted(glob.glob(os.path.join(target, "SAV*.SAV"))):
        name = os.path.basename(f)
        if saves_before.get(name) != os.path.getmtime(f):
            print(f"save written: {name} ({os.path.getsize(f)} bytes)")
    ok = not crashed
    if crashed:
        print("FAIL: dsun.log has a missing function, a fatal error or a stack overflow")
    if game is None:
        print("FAIL: the Loader never started the game")
        ok = False
    elif game_exit != 0:  # (a crash with none of the lines above, or still running: the run failed all the same)
        print(f"FAIL: the game ended with exit code {game_exit}" if game_exit is not None
              else "FAIL: the game was still running after the Loader's play")
        ok = False
    data = kept.get("party")
    if not data:
        print("FAIL: the Loader never wrote its party file")
        ok = False
    else:
        with open(os.path.join(out, "party.bin"), "wb") as f:
            f.write(data)
        rec = struct.calcsize("<72sB64s384s")
        text = []
        natural = struct.unpack("<8b", data[4 + 4 * rec:4 + 4 * rec + 8])
        for m in range(4):
            _, read, names, kit = struct.unpack_from("<72sB64s384s", data, 4 + m * rec)
            names = names.split(b"\0")[0].decode("cp437")
            kit = kit.split(b"\0")[0].decode("cp437")
            claw, bite = natural[2 * m], natural[2 * m + 1]
            text.append(f"member {m + 1}: {names or '-'} | kits: {kit or '-'} | READ {read if read != 255 else '-'} | "
                        f"claw THAC0 {claw if claw != -128 else '-'} | bite THAC0 {bite if bite != -128 else '-'}")
        print("The Loader's party file (as the program reads it):\n  " + "\n  ".join(text))
        with open(os.path.join(out, "party.txt"), "w") as f:
            f.write("\n".join(text) + "\n")
    if not a.no_party_check and not any("the Loader's file" in l and ": read" in l for l in sheet_lines):
        print("FAIL: dsun.log never says the program read the Loader's party file")
        ok = False
    print(f"{len(glob.glob(os.path.join(shots, '*.bmp')))} pictures in {shots}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
