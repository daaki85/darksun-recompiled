#!/bin/sh
# sound_units.sh: the C unit tests of the sound cards (no game needed): the Sound Blaster's DSP commands and
# their data bytes.
# Run from anywhere; PCRECOMP_INCLUDE (or PCRECOMP_INC) names the pcrecomp headers when the submodule is elsewhere.
set -e
cd "$(dirname "$0")/.."
inc=${PCRECOMP_INCLUDE:-${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -o "$out/sb_dsp" tests/sb_dsp.c runtime/sb.c
"$out/sb_dsp"
echo "sound unit tests passed"
