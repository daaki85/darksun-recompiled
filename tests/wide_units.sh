#!/bin/sh
# wide_units.sh: the wide view's C unit tests (no game needed): window mask, hit regions, creation panel.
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
echo "wide unit tests passed"
