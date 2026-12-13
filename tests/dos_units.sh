#!/bin/sh
# dos_units.sh: the runtime's DOS (runtime/dos.c) against what DOS does, in a folder of the test's own (no game needed).
# It needs pcrecomp's cpu.h: the submodule's, or the folder PCRECOMP_INC names.
set -e
cd "$(dirname "$0")/.."
inc=${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -w -I runtime -I "$inc" -o "$out/dos_files" tests/dos_files.c runtime/dos.c
"$out/dos_files"
echo "DOS unit tests passed"
