#!/bin/sh
# Fetch SDL2's MinGW development package and install it under
# /usr/x86_64-w64-mingw32, where cmake/mingw-w64-x86_64.cmake looks for it.
set -e
V=2.30.0
SHA256=d44bd8cd869219f43634a898d7735d0c92d4b2cca129f709dc8b98402b36d5f3   # SDL2-devel-$V-mingw.tar.gz: its SDL2.dll goes into the release
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT   # (the download: gone after a failed step too)
curl -sSL -o "$T/sdl2.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$V/SDL2-devel-$V-mingw.tar.gz"
echo "$SHA256 *$T/sdl2.tar.gz" | sha256sum -c - >/dev/null || { echo "setup_mingw_sdl.sh: the download is not SDL2-devel-$V-mingw.tar.gz (SHA-256 mismatch): nothing installed" >&2; exit 1; }
tar xzf "$T/sdl2.tar.gz" -C "$T"
cp -r "$T/SDL2-$V/x86_64-w64-mingw32/"* /usr/x86_64-w64-mingw32/
mkdir -p third_party/licenses && cp "$T/SDL2-$V/COPYING.txt" third_party/licenses/SDL2.txt
echo "SDL2 $V for x86_64-w64-mingw32 installed"
