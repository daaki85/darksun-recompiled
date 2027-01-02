#!/bin/sh
# setup_builder_tools_linux.sh: the programs a release carries for the player-side builder on Linux
# (tools/build_game.py), made or fetched once into build/builder-tools/linux/ for tools/package_linux.sh:
#
#   python/  Python 3 for x86-64 Linux from python-build-standalone (PSF licence), trimmed to the
#            standard library: runs the builder and the mod's Loader.
#   nasm/    NASM (BSD 2-clause), this system's own package: the mod's builds read the helper's
#            routines from its source with it.
#   innoextract/  innoextract (zlib licence), its maker's build (tools/fetch_innoextract.sh): takes a game's
#            files out of GOG's installer.
#   tcc/     TinyCC for x86-64 Linux (LGPL 2.1), built here from its source at a pinned commit:
#            compiles each game's translated code into its module when GCC fails.
#   sdl2/    SDL2 (zlib licence), built here from its pinned source: the library beside dsun. Ubuntu's
#            own copy needs every X11, Wayland and sound library it was built with to be installed, or the
#            program doesn't start (a stock Ubuntu 26.04 has no libXss.so.1, a stock 22.04 no libdecor-0.so.0).
#            Built the way SDL ships it, it looks for each of them as it starts and does without a missing one.
#
# It also fetches the pinned appimagetool and its type 2 runtime into build/appimage-tools/ for
# tools/package_linux.sh. Needs git, gcc (for TinyCC and SDL2), libsdl2-dev (for the headers of what SDL2
# can use), make, curl, tar, nasm and sha256sum.
# PYTHON_TAR=<the release's .tar.gz> skips the Python download.
set -e
cd "$(dirname "$0")/.."
OUT=$PWD/build/builder-tools/linux
APPIMAGE_TOOLS=$PWD/build/appimage-tools
TCC_REPO=https://github.com/TinyCC/tinycc.git
# mob, 2026-12-14. Later than the Windows builder's e23dabed (2026-10-16): it has upstream's PT_GNU_STACK
# for shared objects and -Wl,-z,noexecstack, without which a module from TinyCC has no PT_GNU_STACK header
# and the dynamic loader refuses to load it where an executable stack is not allowed (Steam runtime,
# Flatpak, hardened hosts).
TCC_COMMIT=4bd5c1995bb52ee860756094a22baff94d2f7a68
# python-build-standalone 20261215, CPython 3.12.16, built against glibc 2.17 (so it runs on Ubuntu 22.04
# and every newer Linux); the SHA-256 is of the release's install_only_stripped archive below.
PY_VERSION=3.12.16
PY_RELEASE=20261215
PY_ASSET="cpython-$PY_VERSION+$PY_RELEASE-x86_64-unknown-linux-gnu-install_only_stripped.tar.gz"
PY_URL="https://github.com/astral-sh/python-build-standalone/releases/download/$PY_RELEASE/cpython-$PY_VERSION%2B$PY_RELEASE-x86_64-unknown-linux-gnu-install_only_stripped.tar.gz"
PY_SHA256=482ab7e324d42b0701f9ae88a8a86e9591b84a9a89d69e91d760796474609aad
# AppImage's appimagetool 1.9.1 and type 2 runtime 20251108 (MIT licence), with their SHA-256s.
APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
APPIMAGE_RUNTIME_SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
# SDL2, the version dsun is compiled against (Ubuntu 22.04's libsdl2-dev).
SDL_VERSION=2.0.20
SDL_URL="https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL2-$SDL_VERSION.tar.gz"
SDL_SHA256=c56aba1d7b5b0e7e999e4a7698c70b63a3394ff9704b5f6e1c57e0c16f04dd06
mkdir -p "$OUT" "$APPIMAGE_TOOLS"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

if [ ! -f "$OUT/tcc/tcc.real" ] || [ "$(cat "$OUT/tcc.stamp" 2>/dev/null)" != "$TCC_COMMIT" ]; then
  echo "TinyCC $TCC_COMMIT"
  rm -f "$OUT/tcc.stamp"
  mkdir -p "$T/stage/gcc/sysroot"
  git clone -q "$TCC_REPO" "$T/stage/tcc"
  git -C "$T/stage/tcc" checkout -q "$TCC_COMMIT"
  # Its own include and libtcc1.a, and the system's headers and start files while it is built. At run
  # time tcc finds the C library headers and start files in the GCC bundle beside it (builder/gcc).
  ln -s /usr "$T/stage/gcc/sysroot/usr"
  (cd "$T/stage/tcc" && ./configure \
     --sysincludepaths='{B}/include:{B}/../gcc/sysroot/usr/include:{B}/../gcc/sysroot/usr/include/x86_64-linux-gnu' \
     --libpaths='{B}:{B}/../gcc/sysroot/usr/lib/x86_64-linux-gnu' \
     --crtprefix='{B}/../gcc/sysroot/usr/lib/x86_64-linux-gnu' >/dev/null \
     && make -s -j4 tcc libtcc1.a >/dev/null 2>&1)
  rm -rf "$OUT/tcc" && mkdir -p "$OUT/tcc"
  cp "$T/stage/tcc/tcc" "$OUT/tcc/tcc.real"
  strip "$OUT/tcc/tcc.real" 2>/dev/null || true
  cp "$T/stage/tcc/libtcc1.a" "$OUT/tcc/"
  cp -r "$T/stage/tcc/include" "$OUT/tcc/include"
  cp "$T/stage/tcc/tcclib.h" "$OUT/tcc/include/" 2>/dev/null || true
  cp "$T/stage/tcc/COPYING" "$OUT/tcc/COPYING.txt"
  # the wrapper: -B makes {B} in its compiled-in paths this folder, wherever the release is unpacked
  cat > "$OUT/tcc/tcc" <<'EOF'
#!/bin/sh
# TinyCC for the builder: this folder's headers and libtcc1.a, and the bundled GCC's C headers and start files.
# -Wl,-z,noexecstack gives a linked module a read/write PT_GNU_STACK, which a sandboxed loader needs.
d=${0%/*}; if [ "$d" = "$0" ]; then d=.; fi
d=$(CDPATH= cd -- "$d" && pwd)
exec "$d/tcc.real" -B "$d" -Wl,-z,noexecstack "$@"
EOF
  chmod +x "$OUT/tcc/tcc"
  printf 'TinyCC, built from %s at commit %s (LGPL 2.1, COPYING.txt).\nIts source: that repository at that commit.\n' "$TCC_REPO" "$TCC_COMMIT" > "$OUT/tcc/SOURCE.txt"
  echo "$TCC_COMMIT" > "$OUT/tcc.stamp"    # (only once it is all installed)
fi

# What python/ was unpacked from, in python.stamp beside it (not in it: the release copies the folder
# whole). A folder from another version or archive, or with no stamp, is made again.
PY_STAMP="$PY_VERSION $PY_SHA256"
if [ -n "$PYTHON_TAR" ]; then
  [ -f "$PYTHON_TAR" ] || { echo "setup_builder_tools_linux.sh: no file $PYTHON_TAR (PYTHON_TAR)" >&2; exit 1; }
  PY_STAMP="$PY_VERSION tar $(sha256sum < "$PYTHON_TAR" | cut -c1-64)"
fi
if [ ! -f "$OUT/python/bin/python3" ] || [ "$(cat "$OUT/python.stamp" 2>/dev/null)" != "$PY_STAMP" ]; then
  echo "Python $PY_VERSION (python-build-standalone $PY_RELEASE)"
  rm -f "$OUT/python.stamp"
  Z=${PYTHON_TAR:-$T/python.tar.gz}
  if [ -z "$PYTHON_TAR" ]; then
    curl -sSfL -o "$Z" "$PY_URL"
    echo "$PY_SHA256 *$Z" | sha256sum -c - >/dev/null || { echo "setup_builder_tools_linux.sh: the download is not $PY_ASSET (SHA-256 mismatch; it has SHA-256 $(sha256sum < "$Z" | cut -c1-64)): nothing unpacked" >&2; exit 1; }
  fi
  rm -rf "$T/py" "$OUT/python" && mkdir -p "$T/py" "$OUT/python"
  tar -xzf "$Z" -C "$T/py"
  mv "$T/py/python/"* "$OUT/python/"
  # Trim what neither the builder nor the mod's Loader loads (Tcl/Tk stays: the Loader's window):
  # pip/ensurepip, idlelib, tests, the embedding headers and shared libpython, the curses/readline modules.
  rm -rf "$OUT/python/include" "$OUT/python/share" \
         "$OUT/python/lib"/libpython3* "$OUT/python/lib/tk9.0/demos" "$OUT/python/lib/tk9.0/images" "$OUT/python/lib/tcl9.0/tzdata" "$OUT/python/lib"/tcl9.0/cookiejar* \
         "$OUT/python/lib/itcl4.3.9" "$OUT/python/lib/thread3.0.7" "$OUT/python/lib/pkgconfig" \
         "$OUT/python/lib/libncursesw.so.6" \
         "$OUT/python/lib/python3.12/site-packages" "$OUT/python/lib/python3.12/ensurepip" \
         "$OUT/python/lib/python3.12/idlelib" \
         "$OUT/python/lib/python3.12/turtledemo" "$OUT/python/lib/python3.12/turtle.py" \
         "$OUT/python/lib/python3.12/pydoc_data" "$OUT/python/lib/python3.12/lib2to3" \
         "$OUT/python/lib/python3.12/config-3.12-x86_64-linux-gnu"
  rm -f "$OUT/python/lib/python3.12/lib-dynload/"_curses*.so \
        "$OUT/python/lib/python3.12/lib-dynload"/readline*.so "$OUT/python/lib/python3.12/lib-dynload"/_crypt*.so
  rm -f "$OUT/python/bin"/2to3* "$OUT/python/bin"/idle3* "$OUT/python/bin"/pip* "$OUT/python/bin"/pydoc3* \
        "$OUT/python/bin"/python*-config
  # One program in bin/, python3 itself, so the release has no symlinks (the archive and AppImage
  # checks carry regular files only); rebuilt Python finds its library by the folder it sits in.
  rm -f "$OUT/python/bin/python" "$OUT/python/bin/python3"
  mv "$OUT/python/bin/python3.12" "$OUT/python/bin/python3"
  find "$OUT/python" -name __pycache__ -type d -prune -exec rm -rf {} +
  cp "$OUT/python/lib/python3.12/LICENSE.txt" "$OUT/python/LICENSE.txt"
  printf 'Python %s, python-build-standalone %s (%s), PSF licence (LICENSE.txt), trimmed to the standard\nlibrary the builder and the Obsidian Edition'"'"'s Loader use (no pip, ensurepip, idlelib or tests).\nSource: %s\nSHA-256: %s\n' \
    "$PY_VERSION" "$PY_RELEASE" "$PY_ASSET" "$PY_URL" "$PY_SHA256" > "$OUT/python/SOURCE.txt"
  echo "$PY_STAMP" > "$OUT/python.stamp"    # (only once it is all unpacked)
fi
sh tools/fetch_numpy.sh linux "$OUT/python/lib/python3.12/site-packages"

if [ ! -f "$OUT/nasm/nasm" ]; then
  echo "NASM (this system's package)"
  mkdir -p "$OUT/nasm"
  cp -L "$(command -v nasm)" "$OUT/nasm/nasm"
  cp /usr/share/doc/nasm/copyright "$OUT/nasm/LICENSE.txt"
  printf '%s, from the Ubuntu package nasm %s (BSD 2-clause, LICENSE.txt).\n' "$("$OUT/nasm/nasm" -v)" "$(dpkg-query -W -f '${Version}' nasm)" > "$OUT/nasm/SOURCE.txt"
fi

if [ ! -f "$OUT/sdl2/libSDL2-2.0.so.0" ] || [ "$(cat "$OUT/sdl2.stamp" 2>/dev/null)" != "$SDL_SHA256" ]; then
  echo "SDL2 $SDL_VERSION"
  rm -f "$OUT/sdl2.stamp"
  curl -sSfL -o "$T/sdl2.tar.gz" "$SDL_URL"
  echo "$SDL_SHA256 *$T/sdl2.tar.gz" | sha256sum -c - >/dev/null || { echo "setup_builder_tools_linux.sh: the download is not SDL2-$SDL_VERSION.tar.gz (SHA-256 mismatch): nothing built" >&2; exit 1; }
  tar -xzf "$T/sdl2.tar.gz" -C "$T"
  (cd "$T/SDL2-$SDL_VERSION" && ./configure --disable-static > "$T/sdl2.log" 2>&1 && make -s -j4 >> "$T/sdl2.log" 2>&1) \
    || { tail -30 "$T/sdl2.log" >&2; exit 1; }
  # What it can use is what this system has headers for: a missing one would leave it out without a word.
  for want in 'Audio drivers .* alsa(dynamic) pulse(dynamic)' 'Video drivers .* x11(dynamic) .*wayland(dynamic)' \
              'X11 libraries .* xcursor .*xinerama xinput2 .*xfixes xrandr xscrnsaver .*xvidmode' 'Using dbus *: YES' 'Using libudev *: YES'; do
    grep -q "$want" "$T/sdl2.log" || { echo "setup_builder_tools_linux.sh: SDL2 was configured without \"$want\" (is libsdl2-dev installed?)" >&2; exit 1; }
  done
  rm -rf "$OUT/sdl2" && mkdir -p "$OUT/sdl2"
  cp -L "$T/SDL2-$SDL_VERSION/build/.libs/libSDL2-2.0.so.0" "$OUT/sdl2/libSDL2-2.0.so.0"
  strip --strip-unneeded "$OUT/sdl2/libSDL2-2.0.so.0"
  echo "$SDL_SHA256" > "$OUT/sdl2.stamp"    # (only once it is all built)
fi

fetch() {   # fetch URL SHA-256 FILE
  [ -f "$3" ] && [ "$(sha256sum < "$3" | cut -c1-64)" = "$2" ] && return 0
  curl -sSfL -o "$3.tmp" "$1"
  echo "$2 *$3.tmp" | sha256sum -c - >/dev/null || { rm -f "$3.tmp"; echo "setup_builder_tools_linux.sh: $1 is not the pinned file (SHA-256 mismatch)" >&2; exit 1; }
  mv "$3.tmp" "$3"
  chmod +x "$3"
}
fetch https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
      "$APPIMAGETOOL_SHA256" "$APPIMAGE_TOOLS/appimagetool-x86_64.AppImage"
fetch https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
      "$APPIMAGE_RUNTIME_SHA256" "$APPIMAGE_TOOLS/runtime-x86_64"
sh tools/fetch_innoextract.sh linux "$OUT/innoextract"
du -sh "$OUT"/* "$APPIMAGE_TOOLS"/*
