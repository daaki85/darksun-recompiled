#!/bin/sh
# bench_title.sh DSUN GAME_DIR LABEL: how fast the program runs Shattered Lands, the same way on
# Linux and Windows. DSUN is a program built with no game in it (-DGAME_BUILDS=none; on Windows the
# release's dsun.exe), or one with the game linked in (then nothing is built). With no game linked,
# the module is built first ($DS_BUILD_ARGS picks the compiler, as for a player), and the build
# time printed. Then the game runs 28 s headless on the title screen, where it waits for a key in a
# loop that tests the clock: the translated code's speed is how many times a second that loop gets
# round to the runtime's tick (DS_TRACE_MOUSE prints the count each second; each tick is 2,000 of
# the loop's backward jumps). Seconds 18 to 24 are averaged, past the intro's loading. One line,
#   LABEL: built in N s, P polls/s on the title screen
# The script fails when those seconds had no polls (the title screen never came), and when the run
# ended with an exit status that is not 0 (a fault after them, or as the 28 s were up: the line then
# ends ", then FAILED (exit N)"); either way the run's last 20 lines are shown.
# With --reuse as a fourth argument, time the title with an already built module.
# The line goes to the output (and to $GITHUB_STEP_SUMMARY when set). Nothing made from the game is kept.
set -e
DSUN=${1:?usage: bench_title.sh DSUN GAME_DIR LABEL}; G=${2:?}; L=${3:?}
T=$(mktemp -d)
case "${4:-}" in
  --reuse) build="existing module" ;;
  "") s=$(date +%s)
      if ! "$DSUN" --headless --build-only --rebuild --game "$G" > "$T/build.txt" 2>&1; then
        cat "$T/build.txt"; rm -rf "$T"; exit 1
      fi
      build="built in $(( $(date +%s) - s )) s" ;;
  *) echo "usage: bench_title.sh DSUN GAME_DIR LABEL [--reuse]" >&2; rm -rf "$T"; exit 2 ;;
esac
rm -f dsun.log
rc=0
DS_TRACE_MOUSE=1 "$DSUN" --headless --seconds 28 --game "$G" > "$T/run.txt" 2>&1 || rc=$?
[ -f dsun.log ] && cat dsun.log >> "$T/run.txt" && rm -f dsun.log   # (Windows: the program's log goes to dsun.log)
p=$(grep "tick polls" "$T/run.txt" | sed -n '18,24p' | awk '{s+=$2; n++} END {printf "%d", n ? s/n : 0}')
line="$L: $build, $p polls/s on the title screen"
[ "$rc" -eq 0 ] || line="$line, then FAILED (exit $rc)"
{ [ "$p" -gt 0 ] && [ "$rc" -eq 0 ]; } || tail -20 "$T/run.txt"
rm -rf "$T"
echo "$line"
[ -z "$GITHUB_STEP_SUMMARY" ] || echo "- $line" >> "$GITHUB_STEP_SUMMARY"
[ "$p" -gt 0 ] && [ "$rc" -eq 0 ]
