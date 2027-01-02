#!/bin/sh
# setup_builder_tools.sh: the programs a release carries for the player-side builder
# (tools/build_game.py), made or fetched once into build/builder-tools/ for tools/package_release.sh:
#
#   tcc/     TinyCC for 64-bit Windows (LGPL 2.1), built here from its source at a pinned commit:
#            it compiles each game's translated code into its module on the player's machine.
#   nasm/    NASM for Windows (BSD 2-clause), built here from Ubuntu's source package: the mod's
#            builds read the helper's routines from its source with it.
#   python/  Python 3 for Windows from python-build-standalone (PSF licence), trimmed: runs the builder
#            and the mod's Loader.
#   innoextract/  innoextract for Windows (zlib licence), its maker's build (tools/fetch_innoextract.sh): takes a
#            game's files out of GOG's installer.
#
# Needs git, MinGW-w64 (x86_64-w64-mingw32-gcc), a C compiler, make, curl, tar, unzip, and apt's source
# packages (deb-src) for nasm. PYTHON_TAR=<the archive below> skips the download.
set -e
cd "$(dirname "$0")/.."
OUT=$PWD/build/builder-tools
TCC_REPO=https://github.com/TinyCC/tinycc.git
TCC_COMMIT=e23dabed154a8495f3ac1ff3cc9d04fa1c207893     # mob, 2026-10-16
# python-build-standalone 20261215, CPython 3.12.16, the Linux release's: python.org's embeddable package,
# used before, has no tkinter, which the mod's Loader needs. The SHA-256 is of the archive below. (Never
# 3.12.8: its Windows programs' certificate was revoked, python.org, 2025-08-28.)
PY_VERSION=3.12.16
PY_RELEASE=20261215
PY_ASSET="cpython-$PY_VERSION+$PY_RELEASE-x86_64-pc-windows-msvc-install_only_stripped.tar.gz"
PY_URL="https://github.com/astral-sh/python-build-standalone/releases/download/$PY_RELEASE/cpython-$PY_VERSION%2B$PY_RELEASE-x86_64-pc-windows-msvc-install_only_stripped.tar.gz"
PY_SHA256=51ce1061f62891598a63d3adefd55d4e6381ac82f2d2dbc7fe352511789831da
mkdir -p "$OUT"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

if [ ! -f "$OUT/tcc/tcc.exe" ]; then
  echo "TinyCC $TCC_COMMIT"
  git clone -q "$TCC_REPO" "$T/tcc-src"
  git -C "$T/tcc-src" checkout -q "$TCC_COMMIT"
  # its library for the Windows target, made by a cross compiler built for this machine
  cp -r "$T/tcc-src" "$T/tcc-cross"
  (cd "$T/tcc-cross" && ./configure >/dev/null && make -s cross-x86_64-win32 >/dev/null 2>&1)
  # tcc.exe itself, by MinGW (its build runs c2str on this machine, so that one is made here first)
  (cd "$T/tcc-src" && ./configure --cpu=x86_64 --targetos=WIN32 --cross-prefix=x86_64-w64-mingw32- >/dev/null \
     && cc -DC2STR conftest.c -o c2str.exe && make -s tcc.exe >/dev/null 2>&1)
  rm -rf "$OUT/tcc" && mkdir -p "$OUT/tcc/lib" "$OUT/tcc/include"
  cp "$T/tcc-src/tcc.exe" "$T/tcc-src/libtcc.dll" "$OUT/tcc/"
  x86_64-w64-mingw32-strip "$OUT/tcc/tcc.exe" "$OUT/tcc/libtcc.dll"
  cp "$T/tcc-cross/x86_64-win32-libtcc1.a" "$OUT/tcc/lib/libtcc1.a"
  cp "$T/tcc-src"/win32/lib/*.def "$OUT/tcc/lib/"
  cp -r "$T/tcc-src"/win32/include/* "$OUT/tcc/include/"
  cp "$T/tcc-src"/include/*.h "$OUT/tcc/include/"
  cp "$T/tcc-src/COPYING" "$OUT/tcc/COPYING.txt"
  printf 'TinyCC, built from %s at commit %s (LGPL 2.1, COPYING.txt).\r\nIts source: that repository at that commit.\r\n' "$TCC_REPO" "$TCC_COMMIT" > "$OUT/tcc/SOURCE.txt"
fi

if [ ! -f "$OUT/nasm/nasm.exe" ]; then
  echo "NASM (Ubuntu's source package)"
  (cd "$T" && apt-get source -qq nasm >/dev/null 2>&1) || { echo "apt-get source nasm failed: deb-src lines are needed in apt's sources"; exit 1; }
  N=$(ls -d "$T"/nasm-*/ | head -1)
  (cd "$N" && ./configure --host=x86_64-w64-mingw32 >/dev/null && make -s nasm.exe >/dev/null 2>&1)
  mkdir -p "$OUT/nasm"
  cp "$N/nasm.exe" "$OUT/nasm/" && x86_64-w64-mingw32-strip "$OUT/nasm/nasm.exe"
  cp "$N/LICENSE" "$OUT/nasm/LICENSE.txt"
  printf 'NASM %s, built from Ubuntu'"'"'s source package (BSD 2-clause, LICENSE.txt).\r\n' "$(basename "$N" | sed 's/nasm-//')" > "$OUT/nasm/SOURCE.txt"
fi

# What python/ was unpacked from, in python.stamp beside it (not in it: the release copies the folder whole). A
# folder from another version or archive, or with no stamp (one made before the stamp was), is made again: a 3.12.8
# left from an earlier run was kept by a check of python.exe alone and packed into the release (Codex's review of #200).
# (an archive given as PYTHON_TAR by its own SHA-256, not its name: one replaced in place is a new one; Codex's review of #204)
PY_STAMP="$PY_VERSION $PY_SHA256"
if [ -n "$PYTHON_TAR" ]; then
  [ -f "$PYTHON_TAR" ] || { echo "setup_builder_tools.sh: no file $PYTHON_TAR (PYTHON_TAR)" >&2; exit 1; }
  PY_STAMP="$PY_VERSION tar $(sha256sum < "$PYTHON_TAR" | cut -c1-64)"
fi
if [ ! -f "$OUT/python/python.exe" ] || [ "$(cat "$OUT/python.stamp" 2>/dev/null)" != "$PY_STAMP" ]; then
  echo "Python $PY_VERSION (python-build-standalone $PY_RELEASE)"
  rm -f "$OUT/python.stamp"
  Z=${PYTHON_TAR:-$T/python.tar.gz}
  if [ -z "$PYTHON_TAR" ]; then
    curl -sSfL -o "$Z" "$PY_URL"
    echo "$PY_SHA256 *$Z" | sha256sum -c - >/dev/null || { echo "setup_builder_tools.sh: the download is not $PY_ASSET (SHA-256 mismatch; it has SHA-256 $(sha256sum < "$Z" | cut -c1-64)): nothing unpacked" >&2; exit 1; }
  fi
  rm -rf "$T/py" "$OUT/python" && mkdir -p "$T/py" "$OUT"
  tar -xzf "$Z" -C "$T/py"
  mv "$T/py/python" "$OUT/python"
  # Trim what neither the builder nor the mod's Loader loads (Tcl/Tk stays: the Loader's window)
  L=$OUT/python/Lib
  rm -rf "$OUT/python/include" "$OUT/python/libs" "$OUT/python/Scripts" "$L/site-packages" "$L/ensurepip" "$L/idlelib" \
         "$L/lib2to3" "$L/pydoc_data" "$L/turtledemo" "$L/turtle.py" "$L/test" "$L/venv" \
         "$OUT/python/tcl/nmake" "$OUT/python/tcl"/tix* "$OUT/python/tcl"/*.lib "$OUT/python/tcl"/*.sh \
         "$OUT/python/tcl/tk8.6/demos" "$OUT/python/tcl/tcl8.6/tzdata" "$OUT/python/DLLs"/_test*.pyd
  find "$OUT/python" -name __pycache__ -type d -prune -exec rm -rf {} +
  printf 'Python %s, python-build-standalone %s (%s), PSF licence (LICENSE.txt), trimmed to the standard\r\nlibrary the builder and the Obsidian Edition'"'"'s Loader use.\r\nSource: %s\r\nSHA-256: %s\r\n' \
    "$PY_VERSION" "$PY_RELEASE" "$PY_ASSET" "$PY_URL" "$PY_SHA256" > "$OUT/python/SOURCE.txt"
  echo "$PY_STAMP" > "$OUT/python.stamp"    # (only once it is all unpacked)
fi
# A release is unzipped over the one before it, and up to 0.2.7 python/ was python.org's embeddable package. Its
# python312._pth, left there, made this Python look in python312.zip and its own folder alone: no Lib, so no
# tkinter for the Loader's window. Its python312.zip is read before Lib. An empty one of each goes over them:
# Python takes an empty ._pth as none, and finds nothing in the zip.
: > "$OUT/python/python312._pth"
sh tools/fetch_numpy.sh windows "$OUT/python/Lib/site-packages"
printf 'PK\005\006\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000' > "$OUT/python/python312.zip"
sh tools/fetch_innoextract.sh windows "$OUT/innoextract"
du -sh "$OUT"/*
