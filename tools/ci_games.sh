#!/bin/sh
# ci_games.sh INSTALL_DIR [OUT_DIR]: the game folders the workflow builds from (OUT_DIR, default
# game: ds1, and ds2 with its game.gog), unpacked with innoextract from the owner's GOG installers
# in a checkout of the private repository daaki85/darksun-installation-files (INSTALL_DIR). CI
# checks that repository out with the INSTALL_FILES_TOKEN secret; nothing here ever downloads a game
# from a public link, and nothing it unpacks may go into an artifact. Needs innoextract.
set -e
IN=${1:?usage: ci_games.sh INSTALL_DIR [OUT_DIR]}
OUT=${2:-game}
DL=$(mktemp -d)
trap 'rm -rf "$DL"' EXIT   # (the joined installers: gone after a failed step too)
sh "$IN/join.sh" "$DL" >/dev/null
for g in ds1:sl ds2:rav; do
  dir=$OUT/${g%%:*}
  [ -f "$dir/DSUN.EXE" ] && continue
  mkdir -p "$dir"
  innoextract -s -d "$dir" "$DL/${g#*:}.exe"
  for f in "$dir"/__support/save/*; do [ -f "$f" ] && [ ! -f "$dir/$(basename "$f")" ] && cp "$f" "$dir/"; done
done
ls "$OUT/ds1/DSUN.EXE" "$OUT/ds2/DSUN.EXE" "$OUT/ds2/game.gog" >/dev/null
echo "the games in $OUT (ds1, ds2)"
