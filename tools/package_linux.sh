#!/bin/sh
# package_linux.sh: the public Linux release, which carries none of the games, as a tarball and an
# AppImage of the same folder (the two Linux downloads RecompLauncher expects).
#
#   tools/pack_gcc_linux.sh build/builder-tools/linux/gcc   (CI's gcc-pack-linux job)
#   tools/setup_builder_tools_linux.sh                      (once: Python, TinyCC, innoextract, SDL2 and appimagetool)
#   tools/package_linux.sh       -> build/release/darksun-recompiled-linux-x64.tar.gz
#                                   build/release/darksun-recompiled-linux-x64.AppImage
#
# The downloads are this project's own work and the free tools it runs on: dsun built with no game in
# it (it loads each game's module), the libraries it needs beside it (SDL2, and the C++/GCC runtime its
# static MT-32 emulator pulls in), and builder/, the player-side builder (tools/build_game.py with the
# tools it runs, pcrecomp's decoder and lifter, the headers the translated code is compiled against,
# the entry-point lists in entries/, GCC, TinyCC, innoextract and a Python 3). On the player's machine the program
# finds their games and, the first time it starts each one, builds its module from their own DSUN.EXE
# into build/<tag> beside itself. Nothing made from a game is in either download: the script refuses
# to pack one, and tools/check_release.py refuses the tarball itself.
set -eu
cd "$(dirname "$0")/.."
ROOT=$PWD
[ "$(uname -sm)" = 'Linux x86_64' ]
TOOLS_DIR=build/builder-tools/linux
for f in gcc/bin/gcc tcc/tcc nasm/nasm python/bin/python3 innoextract/innoextract sdl2/libSDL2-2.0.so.0; do
  [ -f "$TOOLS_DIR/$f" ] || { echo "no $TOOLS_DIR/$f: run tools/setup_builder_tools_linux.sh and tools/pack_gcc_linux.sh first"; exit 1; }
done
APPIMAGE_TOOLS=build/appimage-tools
for f in appimagetool-x86_64.AppImage runtime-x86_64; do
  [ -f "$APPIMAGE_TOOLS/$f" ] || { echo "no $APPIMAGE_TOOLS/$f: run tools/setup_builder_tools_linux.sh first"; exit 1; }
done
[ -d third_party/pcrecomp/tools/lift ] || git submodule update --init --recursive
sh tools/apply_patches.sh >/dev/null   # (a conflicting patch stops the package: its name on stderr)
# The program with no game linked in (GAME_BUILDS names no folder), with $ORIGIN first on its library
# path so it finds the SDL2 beside it wherever the folder is unpacked.
cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DGAME_BUILDS=none -DCMAKE_BUILD_RPATH='$ORIGIN' >/dev/null
cmake --build build/linux-release
NAME=darksun-recompiled
ARCHIVE=$NAME-linux-x64.tar.gz
APPIMAGE=$NAME-linux-x64.AppImage
OUT=build/package/release/$NAME
rm -rf build/package/release build/package/appimage && mkdir -p "$OUT" build/release
cp build/linux-release/dsun "$OUT/"
# The libraries dsun loads that the GNOME runtime and a stock desktop do not promise: SDL2, and the
# C++ and GCC runtimes the static MT-32 emulator brings. SDL2 is our own build (tools/setup_builder_tools_linux.sh
# says why), the other two the build host's copies; the linker finds them through dsun's $ORIGIN.
cp "$TOOLS_DIR/sdl2/libSDL2-2.0.so.0" "$OUT/"
for lib in libstdc++.so.6 libgcc_s.so.1; do
  p=$(ldd build/linux-release/dsun | awk -v lib="$lib" '$1 == lib && $2 == "=>" { print $3; exit }')
  [ -n "$p" ] && [ -f "$p" ] || { echo "package_linux.sh: dsun does not link $lib"; exit 1; }
  cp -L "$p" "$OUT/$lib"
done
# Nothing else may be needed to start: only the C library's own files and those beside dsun. Any other library
# is one some desktop lacks, and there the program ends at once with "cannot open shared object file".
for f in dsun libSDL2-2.0.so.0 libstdc++.so.6 libgcc_s.so.1; do
  for need in $(readelf -d "$OUT/$f" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
    case $need in libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|librt.so.1|ld-linux-x86-64.so.2) continue ;; esac
    [ -f "$OUT/$need" ] || { echo "package_linux.sh: $f needs $need, which a desktop may not have"; exit 1; }
  done
done
sh tools/stage_release_builder.sh "$OUT"
cp third_party/licenses/AppImage-runtime.txt "$OUT/LICENSE-AppImage-runtime.txt"
B=$OUT/builder
cp -r "$TOOLS_DIR/tcc" "$TOOLS_DIR/gcc" "$TOOLS_DIR/nasm" "$TOOLS_DIR/python" "$TOOLS_DIR/innoextract" "$B/"
# upload-artifact does not keep execute bits: make the builder's own programs executable whatever
# the tools folder came with, and check they are before packing them.
for x in python/bin/python3 nasm/nasm innoextract/innoextract tcc/tcc tcc/tcc.real gcc/bin/gcc gcc/bin/gcc.real gcc/bin/as gcc/bin/ld; do
  chmod +x "$B/$x"
  [ -x "$B/$x" ] || { echo "package_linux.sh: $B/$x is not executable"; exit 1; }
done
find "$B/gcc" -type f \( -name cc1 -o -name collect2 \) -exec chmod +x {} +
printf 'This folder is the builder: the first time dsun starts a game it runs\npython/bin/python3 tools/build_game.py, which makes the game'"'"'s module (build/<game>/game.so\nbeside dsun) from your own copy of the game, with gcc/bin/gcc (or tcc/tcc when GCC fails).\nNothing it makes is sent anywhere.\ninnoextract takes a game'"'"'s files out of GOG'"'"'s installer, when you pick one in dsun.\n' > "$B/README.txt"
# The Obsidian Edition, in a folder of its own with its own licence
sh tools/fetch_mod.sh "$OUT"
# The RecompLauncher profile, when the repository has one: at the top of the tarball's folder and at
# the AppDir's root (where RecompLauncher reads it in preference to any downloaded metadata).
if [ -f recomplauncher.json ]; then cp recomplauncher.json "$OUT/"; fi
# Nothing of a game: no image, no translated code, no module, no game file.
bad=$(find "$OUT" \( -iname 'image.bin' -o -iname 'game.dll' -o -iname 'game.so' -o -iname 'recomp_*.c' -o -iname 'drv_*.c' \
                    -o -iname 'recomp_all.h' -o -iname 'layout.h' -o -iname 'drivers.h' -o -iname 'functions.json' \
                    -o -iname 'layout.json' -o -iname 'tag.txt' -o -iname 'built-from.txt' -o -iname 'build.log' \
                    -o -iname '*.gff' \) -print)
[ -z "$bad" ] || { echo "refusing to pack files made from a game:"; echo "$bad"; exit 1; }
find "$OUT" -name __pycache__ -type d -prune -exec rm -rf {} +

# The AppImage: the same folder plus AppRun, the desktop file, the icon and RecompLauncher's metadata.
APP_DIR=build/package/appimage/$NAME
mkdir -p "$(dirname "$APP_DIR")"
cp -a "$OUT" "$APP_DIR"
cp packaging/linux/AppRun packaging/linux/darksun-recompiled.desktop packaging/linux/darksun-recompiled.png "$APP_DIR/"
ln -s darksun-recompiled.png "$APP_DIR/.DirIcon"
chmod +x "$APP_DIR/AppRun"

rm -f "build/release/$ARCHIVE" "build/release/$APPIMAGE"
tar -czf "build/release/$ARCHIVE" -C build/package/release "$NAME"
# appimagetool is itself an AppImage: --appimage-extract-and-run needs no FUSE. The runtime is given
# explicitly (pinned in setup_builder_tools_linux.sh), so nothing is fetched during the build.
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$ROOT/$APPIMAGE_TOOLS/appimagetool-x86_64.AppImage" \
  --runtime-file "$ROOT/$APPIMAGE_TOOLS/runtime-x86_64" --comp zstd \
  "$APP_DIR" "build/release/$APPIMAGE"
chmod +x "build/release/$APPIMAGE"
ls -la "build/release/$ARCHIVE" "build/release/$APPIMAGE"

# The AppImage as it unpacks: the tarball's folder byte for byte, plus only the AppImage's own files.
V=$(mktemp -d)
trap 'rm -rf "$V"' EXIT
( cd "$V" && "$ROOT/build/release/$APPIMAGE" --appimage-extract >/dev/null )
diff -qr --exclude=AppRun --exclude=darksun-recompiled.desktop --exclude=darksun-recompiled.png --exclude=.DirIcon \
  "$OUT" "$V/squashfs-root"
test -x "$V/squashfs-root/AppRun" && test -x "$V/squashfs-root/dsun"
echo "the AppImage unpacks to the release folder"

python3 tools/check_release.py "build/release/$ARCHIVE"
