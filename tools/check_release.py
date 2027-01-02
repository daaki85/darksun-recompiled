#!/usr/bin/env python3
"""check_release.py: refuse a release archive with anything made from the games in it.

    python3 tools/check_release.py build/release/darksun-recompiled-windows-x64.zip
    python3 tools/check_release.py build/release/darksun-recompiled-linux-x64.tar.gz
    python3 tools/check_release.py --self-test

The games' code is SSI's: a release carries only this project's code and the free tools it builds
with, and each player builds their game's module from their own copy (tools/build_game.py). This
reads the packed archive itself, as a player would get it, and fails (exit 1, naming each file) on:

- a file the builder or a developer's build makes from a game, by name: image.bin, game.dll or
  game.so, the lifted code (recomp_*.c, drv_*.c, recomp_all.h, layout.h, drivers.h), the lift's
  lists (functions.json, layout.json, tag.txt), built-from.txt, build.log;
- a game file: the games' programs (DSUN.EXE, DSUNLOG.EXE, DSUNLOG2.EXE, CHARTRAN.EXE; the mod's own
  DSCLOG.EXE and DSCLOG2.EXE only in its folder's dos), their data (*.GFF, *.FLI, *.SAV, *.DRV, *.ADV,
  *.MDI, *.OPL), the sequel's CD (game.gog, its music and speech) and the rest of what GOG installs
  with them, by name;
- any file defining a lifted routine ("void ds1_fn_2E27E(CPU *cpu)", whatever its name or suffix);
- any file holding a lifted routine's symbol (a program, a library, an object or debug file: every
  file of the archive is read, whatever its name says it is);
- a program or library whose table of the games linked in (CMake's games.c: DSUN_BUILTIN_GAMES=)
  says anything but none. The release's dsun.exe must carry
  that marker, and say none: a program built with games in it is never published.

A release carries the Obsidian Edition mod too, a separate program in a folder of its own
(obsidian-edition/, tools/fetch_mod.sh), read by the same rules: it must have its licence and say where
it came from, and its two helpers must be ones this release has entry lists for (builder/entries/), so
the two always fit each other.

A Linux release also carries the libraries beside dsun (SDL2, libstdc++, libgcc_s) and the builder's
bundled Python, GCC, TinyCC, NASM and innoextract under builder/{python,gcc,tcc,nasm,innoextract}/; those files are allowed, and still
read for lifted code and its symbols like every other file. A file under those bundled folders must
be an ELF program/library/object, an archive, or text (headers, scripts, licences, linker scripts):
anything else, a link, or a second `dsun` outside the top folder is refused.
"""
import hashlib
import io
import os
import re
import sys
import tarfile
import zipfile

MADE = re.compile(r"^(image\.bin|game\.(dll|so)|recomp_.*\.c|drv_.*\.c|recomp_all\.h|layout\.h|drivers\.h"
                  r"|functions\.json|layout\.json|tag\.txt|built-from\.txt|build\.log)$", re.I)
GAME_FILES = re.compile(r"^(dsun|dsunlog|dsunlog2|chartran|dsclog|dsclog2|sview|patch|sound_ds|gravis|miditsr|ultramid)\.exe$"
                        r"|^(items\.bin|dj\.dat|dsun_strings\.txt|patch\.rtp|(darksun|ravager|sound)\.bat|sound\.(cfg|ini)"
                        r"|(ssi1|um\d+a?)\.ini|(cluebook|manual)\.pdf|track\d\d\.ogg|goggame-.*)$"
                        r"|\.(gff|fli|sav|drv|adv|mdi|opl|voc|gog|ins|bnk|ad|42h|hda)$", re.I)
LIFTED_TEXT = re.compile(rb"^\s*(static\s+)?void\s+(ds1o?|ds2o?|ct)_fn_[0-9A-Fa-f]{5}\s*\(\s*CPU\s*\*", re.M)
LIFTED_SYMBOL = re.compile(rb"(ds1o?|ds2o?|ct)_fn_[0-9A-F]{5}\x00")
MARKER = re.compile(rb"DSUN_BUILTIN_GAMES=([A-Za-z0-9_,]*)")
BINARY = (".exe", ".dll", ".so", ".pyd")
MOD = "obsidian-edition"
MOD_HELPERS = {"dos/DSCLOG.EXE": "ds1o", "dos/DSCLOG2.EXE": "ds2o"}
MOD_FILES = ("LICENSE", "SOURCE.txt", "FILES.txt", "dsloader/__main__.py", *MOD_HELPERS)
LINUX_LIBS = {"libsdl2-2.0.so.0", "libstdc++.so.6", "libgcc_s.so.1"}


def linux_bundled(parts):
    """Whether PARTS names a file under one of the bundled tools' folders."""
    return len(parts) >= 3 and parts[1] == "builder" and parts[2] in ("python", "gcc", "tcc", "nasm", "innoextract")


def linux_allowed(low, parts):
    """Whether a Linux release may carry a file named LOW (its path split in PARTS): the launcher's
    and builder's sources and notices, the libraries beside dsun, recomplauncher.json, and the
    bundled tools' folders under builder/ (linux_bundled). Every file is still scanned."""
    if low.endswith((".py", ".c", ".h", ".md", ".txt")):
        return True
    if (low.endswith(".json") or low == "license") and parts[1:-1] == ["builder", "tools", "hd2d"]:
        return True
    if len(parts) == 2 and (low in LINUX_LIBS or low == "recomplauncher.json"):
        return True
    return linux_bundled(parts) or (len(parts) > 2 and parts[1] == MOD)


def linux_bundle_ok(data):
    """A bundled tool's file is an ELF program, library or object, an archive, or text (headers,
    scripts, licences, linker scripts); not a DOS/Windows program or other binary."""
    if data[:4] == b"\x7fELF" or data[:8] == b"!<arch>\n":
        return True
    if data[:2] == b"MZ":
        return False
    return b"\x00" not in data


def archive_members(stream, linux):
    if linux:
        with tarfile.open(fileobj=stream, mode="r:gz") as archive:
            for member in archive:
                if member.issym() or member.islnk():
                    yield member.name, None
                    continue
                if not (member.isfile() or member.isdir()):
                    raise ValueError(f"unexpected release member: {member.name}")
                if member.isdir() and "gen" in member.name.split("/"):
                    yield member.name, lambda: b""
                if member.isfile():
                    yield member.name, lambda: archive.extractfile(member).read()
    else:
        with zipfile.ZipFile(stream) as archive:
            for member in archive.infolist():
                if not member.is_dir():
                    yield member.filename, lambda: archive.read(member)


def problems(archive_bytes: bytes) -> list:
    linux = archive_bytes.startswith(b"\x1f\x8b")
    program = "dsun" if linux else "dsun.exe"
    out = []
    programs = 0
    mod, entries = {}, set()                  # the mod's files that must be there; the entry lists' folders
    for name, read in archive_members(io.BytesIO(archive_bytes), linux):
        if read is None:
            out.append(f"{name}: a link, not a file")
            continue
        base = os.path.basename(name)
        parts = name.split("/")
        low = base.lower()
        inside = "/".join(parts[2:])
        if len(parts) > 3 and parts[1:3] == ["builder", "entries"]:
            entries.add(parts[3])
        if len(parts) > 2 and parts[1] == MOD and inside in MOD_FILES:
            mod[inside] = read()
        if low == program:
            if len(parts) != 2:
                out.append(f"{name}: {program} outside the release's top folder")
                continue
            programs += 1  # (the release's own program, at the zip's top folder: checked below)
        elif "gen" in parts or MADE.match(base):
            out.append(f"{name}: made from a game by the builder or a build")
            continue
        elif GAME_FILES.search(base) and not (len(parts) == 4 and parts[1] == MOD and inside in MOD_HELPERS):
            out.append(f"{name}: a game's file")
            continue
        binary = low.endswith(BINARY) or low == program
        bundled = linux and linux_bundled(parts)
        if linux and low != program and not linux_allowed(low, parts):
            out.append(f"{name}: unexpected file in the Linux release")
            continue
        data = read()  # (every file, whatever its name: an object file, a library or a debug file names
        if bundled and not linux_bundle_ok(data):
            out.append(f"{name}: not a bundled tool's program, library, archive or text file")
            continue
        if LIFTED_TEXT.search(data):  # the routines compiled into it, and lifted C may have any suffix, #191)
            out.append(f"{name}: defines a lifted routine")
        if LIFTED_SYMBOL.search(data):
            out.append(f"{name}: holds a lifted routine's symbol")
        if binary:
            for m in MARKER.finditer(data):
                if m.group(1) != b"none":
                    out.append(f"{name}: built with games in it (DSUN_BUILTIN_GAMES={m.group(1).decode()})")
            if low == program and not MARKER.search(data):
                out.append(f"{name}: no DSUN_BUILTIN_GAMES marker: not a program this check knows has no game")
    for f in MOD_FILES:
        if f not in mod:
            out.append(f"{MOD}/{f}: not in the release")
        elif f in MOD_HELPERS:
            lists = f"{MOD_HELPERS[f]}-{hashlib.md5(mod[f]).hexdigest()[:8]}"
            if lists not in entries:
                out.append(f"{MOD}/{f}: no entry lists for it (builder/entries/{lists})")
    if programs != 1:
        out.append(f"the archive has {programs} {program} at its top folder, not one")
    return out


def _zip(files: dict) -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(name, data)
    return buf.getvalue()


def a_mod():
    """The files of a release's Obsidian Edition with nothing wrong in it (for the self-test and the unit tests)."""
    helper = b"MZ the mod's own"
    return {"r/obsidian-edition/LICENSE": b"GPL 3", "r/obsidian-edition/SOURCE.txt": b"from", "r/obsidian-edition/FILES.txt": b"LICENSE",
            "r/obsidian-edition/art/a.png": b"\x89PNG\x00",
            "r/obsidian-edition/dsloader/__main__.py": b"", "r/obsidian-edition/dos/DSCLOG.EXE": helper,
            "r/obsidian-edition/dos/DSCLOG2.EXE": helper,
            **{f"r/builder/entries/{tag}-{hashlib.md5(helper).hexdigest()[:8]}/misses.txt": b"" for tag in ("ds1o", "ds2o")}}


def self_test() -> None:
    """The check passes a clean release and fails each kind of game code planted in it."""
    clean = {"r/dsun.exe": b"MZ...DSUN_BUILTIN_GAMES=none\x00...", "r/SDL2.dll": b"MZ...",
             "r/builder/tools/build_game.py": b"print('builds the player\\'s own game')\n",
             "r/builder/tools/syms.py": b"# names like ds1_fn_2E27E are looked up here\n",
             "r/builder/entries/ds1o-5bed4834/misses.txt": b"083FC\n"}
    mod = a_mod()
    helper = mod["r/obsidian-edition/dos/DSCLOG.EXE"]
    clean.update(mod)
    assert problems(_zip(clean)) == [], problems(_zip(clean))
    planted = {
        "r/builder/gen/recomp_3.c": b"x",
        "r/build/ds1/image.bin": b"x",
        "r/build/ds1/game.dll": b"MZ",
        "r/notes/lifted.txt": b'#include "recomp_all.h"\n\nvoid ds1_fn_2E27E(CPU *cpu)\n{\n',
        "r/builder/python/helper.dll": b"MZ\x00ds2o_fn_1A2B3\x00",
        "r/game/DSUN.EXE": b"MZ",
        "r/game/RESOURCE.GFF": b"GFF",
        "r/builder/obj/recomp_3.o": b"\x7fELF\x00ds1_fn_2E27E\x00",
        "r/builder/libgame.a": b"!<arch>\nds1o_fn_2E27E\x00",
        "r/obsidian-edition/dos/DSUNLOG.EXE": b"MZ",
        "r/obsidian-edition/dos/GPLDATA.GFF": b"GFF",
        "r/dos/DSCLOG.EXE": helper,
        "r/game.pdb": b"Microsoft C/C++ MSF\x00ds2_fn_1A2B3\x00",
        "r/notes/lifted.cpp": b"void ct_fn_0ABCD(CPU *cpu)\n{\n",
    }
    for name, data in planted.items():
        found = problems(_zip({**clean, name: data}))
        assert found and found[0].startswith(name), (name, found)
    for name in ("r/obsidian-edition/LICENSE", f"r/builder/entries/ds2o-{hashlib.md5(helper).hexdigest()[:8]}/misses.txt"):
        assert len(problems(_zip({k: v for k, v in clean.items() if k != name}))) == 1, name
    built = problems(_zip({**clean, "r/dsun.exe": b"MZ...DSUN_BUILTIN_GAMES=ds1,ds1o\x00"}))
    assert built and "built with games" in built[0], built
    unmarked = problems(_zip({**clean, "r/dsun.exe": b"MZ..."}))
    assert unmarked and "no DSUN_BUILTIN_GAMES" in unmarked[0], unmarked
    assert problems(_zip({k: v for k, v in clean.items() if k != "r/dsun.exe"}))
    def linux_archive(files):
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode="w:gz") as archive:
            for name, data in files.items():
                member = tarfile.TarInfo(name)
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
        return buf.getvalue()

    launcher = {"r/dsun": b"ELF...DSUN_BUILTIN_GAMES=none\x00",
                "r/libSDL2-2.0.so.0": b"\x7fELF", "r/libstdc++.so.6": b"\x7fELF", "r/libgcc_s.so.1": b"\x7fELF",
                "r/LICENSE-SDL2.txt": b"zlib licence\n", "r/recomplauncher.json": b"{}\n",
                "r/builder/python/bin/python3.12": b"\x7fELF", "r/builder/python/lib/libz.so.1": b"\x7fELF",
                "r/builder/gcc/bin/gcc": b"#!/bin/sh\n", "r/builder/gcc/lib/fake.a": b"!<arch>\n",
                "r/builder/tools/hd2d/LICENSE": b"MIT\n", "r/builder/tools/hd2d/fixes.json": b"{}\n",
                "r/builder/tcc/tcc.real": b"\x7fELF", "r/builder/README.txt": b"builder\n", **mod}
    assert not problems(linux_archive(launcher)), problems(linux_archive(launcher))
    for name, data in {**planted, "r/build/game.so": b"ELF", "r/gen/x.txt": b"x",
                       "r/title.png": b"x", "r/dsun": b"ELF...DSUN_BUILTIN_GAMES=ds1",
                       "r/builder/python/lib/evil.so": b"ELF\x00ds1_fn_2E27E\x00",
                       "r/builder/gcc/lib/game.so": b"ELF", "r/builder/tcc/recomp_1.c": b"x",
                       "r/builder/python/image.bin": b"x",
                       "r/builder/gcc/lib/payload.bin": b"MZ\x00\x01\x00",
                       "r/builder/python/bin/evil": b"MZ\x00\x01\x00",
                       "r/builder/python/dsun": b"\x7fELF",
                       "r/builder/tcc/notes.txt": b"void ds1_fn_2E27E(CPU *cpu)\n{\n"}.items():
        assert problems(linux_archive({**launcher, name: data})), name
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as archive:
        for name, data in launcher.items():
            member = tarfile.TarInfo(name)
            member.size = len(data)
            archive.addfile(member, io.BytesIO(data))
        link = tarfile.TarInfo("r/builder/python/link")
        link.type = tarfile.SYMTYPE
        link.linkname = "../../dsun"
        archive.addfile(link)
    linked = problems(buf.getvalue())
    assert linked and linked[0].startswith("r/builder/python/link"), linked
    assert problems(linux_archive({"r/dsun": b"ELF"}))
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
    print(f"{argv[1]}: no game code, no game file, its launcher built with no game")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
