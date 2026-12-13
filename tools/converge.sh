#!/bin/sh
# Rebuild with the misses of the last run, run again, until a run finds no new
# address (or ROUNDS rounds). Usage:
#   tools/converge.sh <build dir> <cmake dir> <game dir> [seconds] [extra dsun args...]
set -e
B=$1; C=$2; G=$3; S=${4:-45}
if [ $# -ge 4 ]; then shift 4; else shift $#; fi   # (a shift past the last argument ends dash, whatever follows it)
cd "$(dirname "$0")/.."
# step and compile: a step or a compile that fails stops the rounds (piped into head, cut and grep
# they never did: the round ran the program of the build before and found "no new address")
. tools/step.sh
before=$(md5sum "$B/misses.txt" 2>/dev/null | cut -c1-32)
for round in 1 2 3 4 5 6; do
    step 'head -1' python3 tools/find_funcs.py "$B"
    step 'cut -c1-60' python3 tools/lift.py "$B"
    step 'cut -c1-40' python3 tools/lift_drivers.py "$G/RESOURCE.GFF" "$B"
    cmake -S . -B "$C" >/dev/null
    compile "$C"
    timeout $((S + 30)) "$C/dsun" --game "$G" --build "$B" --headless --seconds "$S" "$@" > "$B/converge.log" 2>&1 || true
    after=$(md5sum "$B/misses.txt" 2>/dev/null | cut -c1-32)
    echo "round $round: $(grep -c 'no function at' "$B/converge.log") misses; $(grep -o '[0-9]* new address' "$B/converge.log" || echo 'no new address')"
    [ "$after" = "$before" ] && break
    before=$after
done
grep -v "^\s*fn_\|(x\|AH=0B\|resize\|stdpatch\|ADV .* +\|ALSA" "$B/converge.log" | tail -25
