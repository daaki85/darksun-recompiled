#!/bin/sh
# Rebuild with the misses of the last run, run again, until a run finds no new
# address (or ROUNDS rounds, 6 unless $ROUNDS says). Usage:
#   tools/converge.sh <build dir> <cmake dir> <game dir> [seconds] [extra dsun args...]
# It ends with 0 only when the list has converged: a round found no new address, and its run ended as a
# good run does, with exit code 0, or with $EXIT for a program that ends by itself with a code of its
# own, which dsun passes on (the transfer utility: EXIT=211). A run that ends otherwise with no new
# address (the program could not start, fell over where no entry was missing, or was stopped at the time
# limit) has no miss in its log either: no clean round, and the script stops (exit 1). Rounds that each
# found a new address, the last one too, are no convergence (exit 2): run it again.
set -e
B=$1; C=$2; G=$3; S=${4:-45}
if [ $# -ge 4 ]; then shift 4; else shift $#; fi   # (a shift past the last argument ends dash, whatever follows it)
cd "$(dirname "$0")/.."
# step and compile: a step or a compile that fails stops the rounds (piped into head, cut and grep
# they never did: the round ran the program of the build before and found "no new address")
. tools/step.sh
# listed: the list as one line, to tell whether a run added to it: nothing for a list that is not there yet
# (a build's first round), else its checksum and size (POSIX's cksum). A list that is there and cannot be
# read stops the script. (`md5sum ... 2>/dev/null | cut` had cut's exit status: with no md5sum on the
# machine, or a list it could not read, the string was empty before the run and after it, "the same",
# and the first round was the last whatever it found.)
listed() {
    [ -f "$B/misses.txt" ] || return 0
    cksum < "$B/misses.txt" || { echo "converge.sh: cannot read $B/misses.txt" >&2; return 1; }
}
before=$(listed)
want=${EXIT:-0}; rounds=${ROUNDS:-6}; converged=; rc=
for round in $(seq 1 "$rounds"); do
    step 'head -1' python3 tools/find_funcs.py --every-switch "$B"
    step 'cut -c1-60' python3 tools/lift.py "$B"
    step 'cut -c1-40' python3 tools/lift_drivers.py "$G/RESOURCE.GFF" "$B"
    cmake -S . -B "$C" >/dev/null
    compile "$C"
    # (the run's exit status kept: `|| true` threw it away, and a run that failed with no new address
    #  was "no new address", a converged list)
    rc=0
    timeout $((S + 30)) "$C/dsun" --game "$G" --build "$B" --headless --seconds "$S" "$@" > "$B/converge.log" 2>&1 || rc=$?
    after=$(listed)
    echo "round $round: $(grep -c 'no function at' "$B/converge.log") misses; $(grep -o '[0-9]* new address' "$B/converge.log" || echo 'no new address')"
    [ "$after" != "$before" ] || { converged=1; break; }
    before=$after
done
grep -v "^\s*fn_\|(x\|AH=0B\|resize\|stdpatch\|ADV .* +\|ALSA" "$B/converge.log" | tail -25
[ -n "$converged" ] || { echo "converge.sh: each of the $rounds rounds found a new address: not converged yet, run it again" >&2; exit 2; }
[ "$rc" = "$want" ] || { echo "converge.sh: round $round found no new address, but its run ended with exit code $rc, not $want: no clean round (its log: $B/converge.log; EXIT=N for a program that ends with a code of its own)" >&2; exit 1; }
