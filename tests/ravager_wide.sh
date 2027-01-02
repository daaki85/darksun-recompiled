#!/bin/sh
# Run from the repo root. Pass a local stock ds2/image.bin for signature and input checks.
set -eu
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CC:-cc} -std=gnu11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all \
    -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime \
    -I"${PCRECOMP_INCLUDE:-third_party/pcrecomp/runtime/recomp16}" \
    $(pkg-config --cflags sdl2) tests/ravager_wide.c runtime/wide.c runtime/sound_place.c runtime/host_names.c runtime/pointer_test.c runtime/wide_screens.c runtime/wide_windows.c runtime/wide_things.c runtime/fight_text.c runtime/wide_creation.c runtime/conversation_art.c runtime/ravager_blit.c runtime/own_colors.c runtime/shines.c runtime/paints.c runtime/wide_rich.c runtime/wide_sun.c runtime/wide_relief.c runtime/wide_walls.c runtime/wide_shed.c runtime/wide_cut.c \
    $(pkg-config --libs sdl2) -lm -o "$dir/check"
"$dir/check"
if [ "$#" -gt 0 ]; then
    unset DS_WIDE DS_RAV_WIDTH DS_RAV_RIM_HZ
    "$dir/check" "$1"
    for addr in 27022 225ae 1d6fe 1d6bb 2ea62 14a87 15952 17a8a; do
        "$dir/check" "$1" "$addr"
    done
fi
