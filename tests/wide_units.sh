#!/bin/sh
# wide_units.sh: the wide view's C unit tests (no game needed): window mask, hit regions, creation panel, the pointer off the game's screen, map zoom, the passes' memory copy, where game data may be read; and the builder's command line on Windows.
# One command a line, so set -e stops at a compile failure too.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -Wall -o "$out/wide_windows" tests/wide_windows.c runtime/wide_windows.c
"$out/wide_windows"
cc -O1 -Wall -o "$out/panel_hit" tests/panel_hit.c
"$out/panel_hit"
cc -O1 -Wall -DCREATION_PURE -o "$out/wide_creation" tests/wide_creation.c runtime/wide_creation.c
"$out/wide_creation"
cc -O1 -Wall -o "$out/wide_pointer" tests/wide_pointer.c runtime/wide_pointer.c
"$out/wide_pointer"
cc -O1 -Wall -o "$out/wide_zoom" tests/wide_zoom.c
"$out/wide_zoom"
cc -O1 -Wall -o "$out/wide_copy" tests/wide_copy.c
"$out/wide_copy"
cc -O1 -Wall -o "$out/guest_data" tests/guest_data.c
"$out/guest_data"
cc -O1 -Wall -o "$out/win_quote" tests/win_quote.c
"$out/win_quote"
echo "wide unit tests passed"
