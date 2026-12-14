#!/bin/sh
# setup_builder_tools.sh: the three programs a release carries for the player-side builder
# (tools/build_game.py), made or fetched once into build/builder-tools/ for tools/package_release.sh:
#
#   tcc/     TinyCC for 64-bit Windows (LGPL 2.1), built here from its source at a pinned commit:
#            it compiles each game's translated code into its module on the player's machine.
#   nasm/    NASM for Windows (BSD 2-clause), built here from Ubuntu's source package: the mod's
#            builds read the helper's routines from its source with it.
#   python/  Python's embeddable package for Windows (PSF licence): runs the builder.
#
# Needs git, MinGW-w64 (x86_64-w64-mingw32-gcc), a C compiler, make, curl, unzip, and apt's source
# packages (deb-src) for nasm. PYTHON_ZIP=<a python-X.Y.Z-embed-amd64.zip> skips the download.
set -e
cd "$(dirname "$0")/.."
OUT=$PWD/build/builder-tools
TCC_REPO=https://github.com/TinyCC/tinycc.git
TCC_COMMIT=e23dabed154a8495f3ac1ff3cc9d04fa1c207893     # mob, 2026-10-16
# 3.12.10, not 3.12.8: the certificate 3.12.8's Windows programs were signed with was revoked (python.org, 2025-08-28),
# so Windows may warn about or refuse its python.exe. python.org's release page gives the zip's MD5,
# fe8ef205f2e9c3ba44d0cf9954e1abd3; the SHA-256 below is of the zip with that MD5, fetched from python.org.
PY_VERSION=3.12.10
PY_SHA256=4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3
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
# folder from another version or zip, or with no stamp (one made before the stamp was), is made again: a 3.12.8
# left from an earlier run was kept by a check of python.exe alone and packed into the release (Codex's review of #200).
# (a zip given as PYTHON_ZIP by its own SHA-256, not its name: one replaced in place is a new zip; Codex's review of #204)
PY_STAMP="$PY_VERSION $PY_SHA256"
if [ -n "$PYTHON_ZIP" ]; then
  [ -f "$PYTHON_ZIP" ] || { echo "setup_builder_tools.sh: no file $PYTHON_ZIP (PYTHON_ZIP)" >&2; exit 1; }
  PY_STAMP="$PY_VERSION zip $(sha256sum < "$PYTHON_ZIP" | cut -c1-64)"
fi
if [ ! -f "$OUT/python/python.exe" ] || [ "$(cat "$OUT/python.stamp" 2>/dev/null)" != "$PY_STAMP" ]; then
  echo "Python $PY_VERSION (embeddable package)"
  rm -f "$OUT/python.stamp"
  Z=${PYTHON_ZIP:-$T/python.zip}
  if [ -z "$PYTHON_ZIP" ]; then
    curl -sSfL -o "$Z" "https://www.python.org/ftp/python/$PY_VERSION/python-$PY_VERSION-embed-amd64.zip"
    echo "$PY_SHA256 *$Z" | sha256sum -c - >/dev/null || { echo "setup_builder_tools.sh: the download is not python-$PY_VERSION-embed-amd64.zip (SHA-256 mismatch; it has MD5 $(md5sum < "$Z" | cut -c1-32), SHA-256 $(sha256sum < "$Z" | cut -c1-64)): nothing unpacked" >&2; exit 1; }
  fi
  rm -rf "$OUT/python" && mkdir -p "$OUT/python" && unzip -q "$Z" -d "$OUT/python"
  echo "$PY_STAMP" > "$OUT/python.stamp"    # (only once it is all unpacked)
  # The embeddable package ignores PYTHONPATH and the script's folder unless its ._pth says so:
  # the builder's tools import each other from their own folder (they put it on sys.path
  # themselves), so the default ._pth (the zip of the standard library, and this folder) is kept.
fi
du -sh "$OUT"/*
