#!/bin/sh
# package_release.sh: the public Windows release, which carries none of the games.
#
#   tools/setup_mingw_sdl.sh       (once: SDL2 for MinGW)
#   tools/setup_builder_tools.sh   (once: TinyCC, NASM, Python and innoextract for the builder)
#   tools/package_release.sh       -> build/release/darksun-recompiled-windows-x64.zip
#
# The zip is this project's own work and the free tools it runs on: dsun.exe built with no game in
# it (it loads each game's module), SDL2.dll, and builder/, the player-side builder
# (tools/build_game.py with the tools it runs, pcrecomp's decoder and lifter, the headers the
# translated code is compiled against, the entry-point lists in entries/, TinyCC, NASM, innoextract and a
# Python), and obsidian-edition/, the mod. On the player's machine the program finds their games and, the first time
# it starts each one, builds its module from their own DSUN.EXE into build/<tag> beside itself.
# Nothing made from a game is in the zip: the script refuses to pack one, and tools/check_release.py
# refuses the zip itself (run here and by CI's release job before the zip is uploaded).
#
# (tools/package_windows.sh still makes the private test zip with the games built in.)
set -e
cd "$(dirname "$0")/.."
TOOLS_DIR=build/builder-tools
for f in tcc/tcc.exe nasm/nasm.exe python/python.exe innoextract/innoextract.exe; do
  [ -f "$TOOLS_DIR/$f" ] || { echo "no $TOOLS_DIR/$f: run tools/setup_builder_tools.sh first"; exit 1; }
done
[ -d third_party/pcrecomp/tools/lift ] || git submodule update --init --recursive
sh tools/apply_patches.sh >/dev/null   # (a conflicting patch stops the package: its name on stderr)
# The program with no game linked in (GAME_BUILDS names no folder).
cmake -S . -B build/win-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAME_BUILDS=none \
      -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake >/dev/null
cmake --build build/win-release
NAME=darksun-recompiled
OUT=build/package/release/$NAME
rm -rf build/package/release && mkdir -p "$OUT"
cp build/win-release/dsun.exe "$OUT/"
cp recomplauncher.json "$OUT/"
cp /usr/x86_64-w64-mingw32/bin/SDL2.dll "$OUT/"
sh tools/stage_release_builder.sh "$OUT"
B=$OUT/builder
cp -r "$TOOLS_DIR/tcc" "$TOOLS_DIR/nasm" "$TOOLS_DIR/python" "$TOOLS_DIR/innoextract" "$B/"
# GCC (tools/pack_gcc.sh, made on Windows by CI's gcc-pack job): when it is there the builder uses it
# (the game about three times as fast as with TinyCC), else TinyCC alone
if [ -f "$TOOLS_DIR/gcc/mingw64/bin/gcc.exe" ]; then cp -r "$TOOLS_DIR/gcc" "$B/"; else echo "no GCC in $TOOLS_DIR/gcc: the release builds with TinyCC only"; fi
printf 'This folder is the builder: the first time dsun.exe starts a game it runs\r\npython\\python.exe tools\\build_game.py, which makes the game'"'"'s module (build\\<game>\\game.dll\r\nbeside dsun.exe) from your own copy of the game, with gcc\\mingw64\\bin\\gcc.exe (or tcc\\tcc.exe when GCC fails).\r\nNothing it makes is sent anywhere.\r\ninnoextract takes a game'"'"'s files out of GOG'"'"'s installer, when you pick one in dsun.exe.\r\n' > "$B/README.txt"
# The Obsidian Edition, in a folder of its own with its own licence
sh tools/fetch_mod.sh "$OUT"
# Nothing of a game: no image, no translated code, no module, no game file.
bad=$(find "$OUT" \( -iname 'image.bin' -o -iname 'game.dll' -o -iname 'game.so' -o -iname 'recomp_*.c' -o -iname 'drv_*.c' \
                    -o -iname '*.gff' -o -iname 'dsun.exe' -path '*/builder/*' -o -iname 'functions.json' -o -iname 'layout.json' \) -print)
[ -z "$bad" ] || { echo "refusing to pack files made from a game:"; echo "$bad"; exit 1; }
find "$OUT" -name __pycache__ -type d -prune -exec rm -rf {} +
mkdir -p build/release
(cd build/package/release && rm -f ../../release/darksun-recompiled-windows-x64.zip && zip -qr ../../release/darksun-recompiled-windows-x64.zip "$NAME")
ls -la build/release/darksun-recompiled-windows-x64.zip
# The zip as a player gets it, read again: no game code, no game file, dsun.exe built with no game
python3 tools/check_release.py build/release/darksun-recompiled-windows-x64.zip
