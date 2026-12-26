#!/usr/bin/env bash
# ci_bundle.sh pack FILE | open FILE: what the workflow's linux-build job hands to the machines that test it: the
# program and its builds (build/, without the compiler's objects), the two games (game/) and the mod (mod/, without its
# git history, pages and play logs), as one file encrypted with $KEY. Everything in it is made from the games, and the
# file is kept in GitHub's cache, so it is never written unencrypted, and `pack` refuses to run with no key.
set -euo pipefail
cd "$(dirname "$0")/.."
usage='usage: KEY=... ci_bundle.sh pack|open FILE'
FILE=${2:?$usage}
: "${KEY:?$usage}"
export KEY
case "$1" in
  pack)
    for f in build/cmake/dsun game/ds1/DSUN.EXE game/ds2/DSUN.EXE mod/obsidian-edition/dsloader/launch.py mod/playtest; do
      [ -e "$f" ] || { echo "ci_bundle.sh: no $f to pack" >&2; exit 1; }
    done
    tar --exclude=build/cmake/CMakeFiles --exclude=build/tests --exclude=mod/obsidian-edition/docs --exclude=mod/playtest/logs \
        --exclude=mod/playtest/reviews -c build game mod/obsidian-edition mod/playtest \
      | zstd -q -T0 -3 | openssl enc -aes-256-cbc -pbkdf2 -salt -pass env:KEY -out "$FILE"
    echo "packed: $(du -h "$FILE" | cut -f1)" ;;
  open)
    openssl enc -d -aes-256-cbc -pbkdf2 -pass env:KEY -in "$FILE" | zstd -dc | tar -x
    rm -f "$FILE"
    [ -x build/cmake/dsun ] || { echo "ci_bundle.sh: no build/cmake/dsun in $FILE" >&2; exit 1; } ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
