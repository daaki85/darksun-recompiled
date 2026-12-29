#!/bin/sh
# dos_units.sh: the runtime's DOS (runtime/dos.c) against what DOS does, in a folder of the test's own, and its saves against
# every fault (runtime/own_saves.h), and the far heap's
# upper-memory blocks (runtime/code_names.c), and the BIOS's text screen (runtime/bios.c, under the address sanitizer), and
# dsun.ini's writing (runtime/ini_file.h), the list of entries a run adds to (runtime/inside_list.h), and the way back from the mod's helper with every list of
# entries (runtime/dispatch.c). No game needed.
# It needs pcrecomp's cpu.h: the submodule's, or the folder PCRECOMP_INC names.
set -e
cd "$(dirname "$0")/.."
inc=${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -w -I runtime -I "$inc" -o "$out/dos_files" tests/dos_files.c runtime/dos.c
"$out/dos_files"
cc -O1 -w -I runtime -I "$inc" -o "$out/own_saves" tests/own_saves.c
TMPDIR="$out" "$out/own_saves"
cc -O1 -w -I runtime -I "$inc" -o "$out/far_heap" tests/far_heap.c runtime/code_names.c
"$out/far_heap"
cc -O1 -w -g -fsanitize=address -I runtime -I "$inc" -o "$out/bios_text" tests/bios_text.c runtime/bios.c
"$out/bios_text"
cc -O1 -Wall -g -fsanitize=address -o "$out/ini_file" tests/ini_file.c
"$out/ini_file" "$out/dsun.ini"
cc -O1 -Wall -g -fsanitize=address -I runtime -o "$out/inside_list" tests/inside_list.c
"$out/inside_list" "$out/inside.txt"
cc -O1 -Wall -g -fsanitize=address -I runtime -I "$inc" -o "$out/helper_return" tests/helper_return.c
"$out/helper_return" entries/*/inside.txt
echo "DOS unit tests passed"
