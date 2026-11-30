#!/usr/bin/env python3
"""check_release.py: refuse a release zip with anything made from the games in it.

    python3 tools/check_release.py build/release/darksun-recompiled-windows-x64.zip
    python3 tools/check_release.py --self-test

The games' code is SSI's: a release carries only this project's code and the free tools it builds
with, and each player builds their game's module from their own copy (tools/build_game.py). This
reads the packed archive itself, as a player would get it, and fails (exit 1, naming each file) on:

- a file the builder or a developer's build makes from a game, by name: image.bin, game.dll or
  game.so, the lifted code (recomp_*.c, drv_*.c, recomp_all.h, layout.h, drivers.h), the lift's
  lists (functions.json, layout.json, tag.txt), built-from.txt, build.log;
- a game file: the games' programs (DSUN.EXE, DSUNLOG.EXE, DSUNLOG2.EXE, CHARTRAN.EXE, the mod's
  DSCLOG.EXE and DSCLOG2.EXE, which the mod's Loader brings itself) and their data (*.GFF, *.FLI,
  *.SAV, *.DRV, *.ADV, *.MDI, *.OPL);
- any text file defining a lifted routine ("void ds1_fn_2E27E(CPU *cpu)", whatever its name);
- any program or library holding a lifted routine's symbol, or the table of the games linked in
  (CMake's games.c: DSUN_BUILTIN_GAMES=) saying anything but none. The release's dsun.exe must carry
  that marker, and say none: a program built with games in it is never published.
"""
import io
import os
import re
import sys
import zipfile

MADE = re.compile(r"^(image\.bin|game\.(dll|so)|recomp_.*\.c|drv_.*\.c|recomp_all\.h|layout\.h|drivers\.h"
                  r"|functions\.json|layout\.json|tag\.txt|built-from\.txt|build\.log)$", re.I)
GAME_FILES = re.compile(r"^(dsun|dsunlog|dsunlog2|chartran|dsclog|dsclog2)\.exe$|\.(gff|fli|sav|drv|adv|mdi|opl)$", re.I)
LIFTED_TEXT = re.compile(rb"^\s*(static\s+)?void\s+(ds1o?|ds2o?|ct)_fn_[0-9A-Fa-f]{5}\s*\(\s*CPU\s*\*", re.M)
LIFTED_SYMBOL = re.compile(rb"(ds1o?|ds2o?|ct)_fn_[0-9A-F]{5}\x00")
MARKER = re.compile(rb"DSUN_BUILTIN_GAMES=([A-Za-z0-9_,]*)")
TEXT = (".c", ".h", ".py", ".txt", ".md", ".json", ".toml", ".sh", ".bat", ".cmake", ".inc", ".asm")
BINARY = (".exe", ".dll", ".so", ".pyd")
PROGRAM = "dsun.exe"


def problems(zip_bytes: bytes) -> list:
    """What in the zip is made from a game (an empty list: none)."""
    out = []
    programs = 0
    with zipfile.ZipFile(io.BytesIO(zip_bytes)) as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            name = info.filename
            base = os.path.basename(name)
            parts = name.split("/")
            if base.lower() == PROGRAM and len(parts) == 2:
                programs += 1  # (the release's own program, at the zip's top folder: checked below)
            elif MADE.match(base):
                out.append(f"{name}: made from a game by the builder or a build")
                continue
            elif GAME_FILES.search(base):
                out.append(f"{name}: a game's file")
                continue
            low = base.lower()
            if not low.endswith(TEXT + BINARY):
                continue
            data = z.read(info)
            if low.endswith(TEXT) and LIFTED_TEXT.search(data):
                out.append(f"{name}: defines a lifted routine")
            if low.endswith(BINARY):
                if LIFTED_SYMBOL.search(data):
                    out.append(f"{name}: holds a lifted routine's symbol")
                for m in MARKER.finditer(data):
                    if m.group(1) != b"none":
                        out.append(f"{name}: built with games in it (DSUN_BUILTIN_GAMES={m.group(1).decode()})")
                if low == PROGRAM and len(parts) == 2 and not MARKER.search(data):
                    out.append(f"{name}: no DSUN_BUILTIN_GAMES marker: not a program this check knows has no game")
    if programs != 1:
        out.append(f"the zip has {programs} {PROGRAM} at its top folder, not one")
    return out


def _zip(files: dict) -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(name, data)
    return buf.getvalue()


def self_test() -> None:
    """The check passes a clean release and fails each kind of game code planted in it."""
    clean = {"r/dsun.exe": b"MZ...DSUN_BUILTIN_GAMES=none\x00...", "r/SDL2.dll": b"MZ...",
             "r/builder/tools/build_game.py": b"print('builds the player\\'s own game')\n",
             "r/builder/tools/syms.py": b"# names like ds1_fn_2E27E are looked up here\n",
             "r/builder/entries/ds1o-5bed4834/misses.txt": b"083FC\n"}
    assert problems(_zip(clean)) == [], problems(_zip(clean))
    planted = {
        "r/builder/gen/recomp_3.c": b"x",
        "r/build/ds1/image.bin": b"x",
        "r/build/ds1/game.dll": b"MZ",
        "r/notes/lifted.txt": b'#include "recomp_all.h"\n\nvoid ds1_fn_2E27E(CPU *cpu)\n{\n',
        "r/builder/python/helper.dll": b"MZ\x00ds2o_fn_1A2B3\x00",
        "r/game/DSUN.EXE": b"MZ",
        "r/game/RESOURCE.GFF": b"GFF",
    }
    for name, data in planted.items():
        found = problems(_zip({**clean, name: data}))
        assert found and found[0].startswith(name), (name, found)
    built = problems(_zip({**clean, "r/dsun.exe": b"MZ...DSUN_BUILTIN_GAMES=ds1,ds1o\x00"}))
    assert built and "built with games" in built[0], built
    unmarked = problems(_zip({**clean, "r/dsun.exe": b"MZ..."}))
    assert unmarked and "no DSUN_BUILTIN_GAMES" in unmarked[0], unmarked
    assert problems(_zip({k: v for k, v in clean.items() if k != "r/dsun.exe"}))
    print("check_release: self-test passed")


def main(argv) -> int:
    if argv[1:] == ["--self-test"]:
        self_test()
        return 0
    if len(argv) != 2:
        print(__doc__.strip().splitlines()[2], file=sys.stderr)
        return 2
    with open(argv[1], "rb") as f:
        found = problems(f.read())
    if found:
        print(f"{argv[1]}: refused, it holds what is made from a game:", file=sys.stderr)
        for line in found:
            print("  " + line, file=sys.stderr)
        return 1
    print(f"{argv[1]}: no game code, no game file, its dsun.exe built with no game")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
