#!/bin/sh
# linux_release_build.sh DOWNLOAD GAME_DIR: a release's first start, as a player has it: Shattered
# Lands' module built from the game's own folder with the release's Python and GCC, with no system
# Python, GCC, TinyCC or SDL2 available. Run as an ordinary user in an empty, writable directory.
# DOWNLOAD is the Linux release's tarball or AppImage. Nothing made from the game is kept.
set -eu
DL=${1:?usage: linux_release_build.sh DOWNLOAD GAME_DIR}; GAME=${2:?}
case "$DL" in
  *.AppImage)
    cp "$DL" ./darksun-recompiled.AppImage && chmod +x ./darksun-recompiled.AppImage
    ./darksun-recompiled.AppImage --appimage-extract >/dev/null
    dir=$PWD/squashfs-root;;
  *)
    tar -xzf "$DL"
    dir=$PWD/darksun-recompiled;;
esac
cleanup() { rm -rf "$dir" "$PWD/build.txt" "$PWD/darksun-recompiled.AppImage"; }
trap cleanup EXIT
ldd "$dir/dsun" | grep -F "libSDL2-2.0.so.0 => $dir/libSDL2-2.0.so.0" >/dev/null || {
  echo "dsun did not load the SDL2 beside it:"; ldd "$dir/dsun"; exit 1; }
if ! "$dir/dsun" --headless --game "$GAME" --build-only --build-yes > build.txt 2>&1; then
  cat build.txt; echo "dsun could not build $GAME"; exit 1
fi
grep -F "building: $dir/builder/python/bin/python3 -E -s $dir/builder/tools/build_game.py" build.txt >/dev/null || {
  cat build.txt; echo "the builder did not run the release's own Python"; exit 1; }
[ -f "$dir/build/ds1/game.so" ] || { echo "no build/ds1/game.so"; exit 1; }
[ -f "$dir/build/ds1/built-from.txt" ] || { echo "no build/ds1/built-from.txt"; exit 1; }
grep -F 'format=2' "$dir/build/ds1/built-from.txt" >/dev/null
grep -F 'KB (gcc)' "$dir/build/ds1/build.log" >/dev/null || {
  echo "the module was not compiled with the release's GCC:"; tail -5 "$dir/build/ds1/build.log"; exit 1; }
echo "$1: built build/ds1/game.so with the release's Python and GCC ($(wc -c < "$dir/build/ds1/game.so") bytes)"
