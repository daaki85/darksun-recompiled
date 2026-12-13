#!/bin/sh
# cd_units.sh: the C unit tests of the sequel's CD side (no game needed): unpacking a CD image, and a music
# track's end (with tracks the test makes; it needs SDL2's headers and library, as the program does).
# Run from anywhere; PCRECOMP_INCLUDE names the pcrecomp headers when the submodule is elsewhere.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INCLUDE:-third_party/pcrecomp/runtime/recomp16}" -o "$out/iso_unpack" tests/iso_unpack.c runtime/iso.c
"$out/iso_unpack"
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INCLUDE:-third_party/pcrecomp/runtime/recomp16}" -Ithird_party/stb $(pkg-config --cflags sdl2) -o "$out/cd_play" tests/cd_play.c runtime/cd.c $(pkg-config --libs sdl2) -lm
"$out/cd_play"
echo "CD unit tests passed"
