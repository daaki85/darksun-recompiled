#!/bin/sh
# cd_units.sh: the C unit tests of the sequel's CD side (no game needed): unpacking a CD image.
# Run from anywhere; PCRECOMP_INCLUDE names the pcrecomp headers when the submodule is elsewhere.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INCLUDE:-third_party/pcrecomp/runtime/recomp16}" -o "$out/iso_unpack" tests/iso_unpack.c runtime/iso.c
"$out/iso_unpack"
echo "CD unit tests passed"
