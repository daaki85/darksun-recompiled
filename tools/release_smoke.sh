#!/bin/sh
# release_smoke.sh DSUN SL_DIR RAV_DIR [MOD]: a release's first starts, as a player has them. DSUN is a
# program built with no game in it (-DGAME_BUILDS=none; on Windows the release's dsun.exe). Each game
# is built from the game's own folder (dsun --build-only, the player's "Build it"), then run 30 s
# headless, and its log read for the faults the suite looks for: Wake of the Ravager, and with MOD
# (the mod's obsidian-edition folder, its dos folder prepared by the mod's Loader) Shattered Lands
# and Wake of the Ravager with the Obsidian Edition, as the Loader starts them. (Shattered Lands
# alone is tools/bench_title.sh's.) One line a game goes to the output and to $GITHUB_STEP_SUMMARY;
# the exit status is 1 when any game failed. Nothing made from a game is kept: the builds stay beside
# DSUN (build/<tag>), for the caller to delete. $RELEASE_SMOKE_GAMES picks some of them (ds2, ds1o,
# ds2o; default all three), for the workflow's Windows jobs that start them side by side: its tags are
# the shell's words, so spaces, tabs and new lines between them are all one. A game asked for by name
# there must start: the mod's two with no MOD, or a tag that is none of the three, fail the run (the
# games that can start are still tried). With the variable not set, empty or all blanks, no MOD means
# Wake of the Ravager alone.
DSUN=${1:?usage: release_smoke.sh DSUN SL_DIR RAV_DIR [MOD]}; SL=${2:?}; RAV=${3:?}; MOD=$4
T=$(mktemp -d)
fail=0
ran=0
GAMES=" "   # the games to start, each tag between two spaces
say() { echo "$1"; [ -z "$GITHUB_STEP_SUMMARY" ] || echo "- $1" >> "$GITHUB_STEP_SUMMARY"; }
set -f   # (a tag is a word, never a pattern of file names)
for tag in ${RELEASE_SMOKE_GAMES:-}; do   # each game asked for by name, and what it needs
  GAMES="$GAMES$tag "   # (the words checked here are the words started below, whatever stood between them)
  case "$tag" in
    ds2) ;;
    ds1o|ds2o) [ -n "$MOD" ] || { say "$tag was asked for and not started: it needs MOD (the mod's obsidian-edition folder)"; fail=1; } ;;
    *) say "$tag was asked for and not started: it is none of ds2, ds1o, ds2o"; fail=1 ;;
  esac
done
set +f
[ "$GAMES" != " " ] || GAMES=" ds2 ds1o ds2o "   # (none named: all three)
one() {   # one TAG LABEL ARGS...: build, run, read the log
  case "$GAMES" in *" $1 "*) ;; *) return ;; esac
  shift; L=$1; shift
  ran=$((ran + 1))
  s=$(date +%s)
  if "$DSUN" --headless --build-only "$@" > "$T/build.txt" 2>&1; then b=$(( $(date +%s) - s ))
  else
    [ -f dsun.log ] && cat dsun.log >> "$T/build.txt"
    tail -30 "$T/build.txt"; line="$L: NOT BUILT"; fail=1
    say "$line"
    rm -f dsun.log; return
  fi
  rm -f dsun.log
  "$DSUN" --headless --seconds 30 "$@" > "$T/run.txt" 2>&1; rc=$?
  [ -f dsun.log ] && cat dsun.log >> "$T/run.txt" && rm -f dsun.log   # (Windows: the program's log goes to dsun.log)
  bad=
  for pat in 'no function at' 'unhandled' 'fatal:' 'is not code' 'Stack overflow' 'not the one this build was lifted from'; do
    n=$(grep -c -F "$pat" "$T/run.txt")
    [ "$n" -eq 0 ] || bad="$bad $n x \"$pat\";"
  done
  if [ "$rc" -ne 0 ] || [ -n "$bad" ]; then
    tail -30 "$T/run.txt"; line="$L: built in $b s, then FAILED (exit $rc;$bad)"; fail=1
  else line="$L: built in $b s, ran 30 s clean"; fi
  say "$line"
}
one ds2 "Wake of the Ravager" --game "$RAV"
if [ -n "$MOD" ]; then
  one ds1o "Shattered Lands, Obsidian Edition" --game "$SL" --mod "$MOD"
  one ds2o "Wake of the Ravager, Obsidian Edition" --game "$RAV" --cd "$MOD/dos"
fi
if [ "$ran" -eq 0 ]; then   # (a tag that is none of the three, or the mod's games with no MOD: nothing was tried)
  line="no game was started: RELEASE_SMOKE_GAMES is \"${RELEASE_SMOKE_GAMES:-}\"${MOD:+, MOD $MOD}"; fail=1
  say "$line"
fi
rm -rf "$T"
exit $fail
