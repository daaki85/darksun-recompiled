#!/bin/sh
# game_strings.sh BUILD GAME_DIR: a translation's DSUN_STRINGS.TXT in GAME_DIR (any case) into the
# build folder BUILD, after tools/find_funcs.py and before tools/lift.py (tools/game_strings.py);
# nothing when the game folder has none. The developers' scripts' step: the player's builder
# (tools/build_game.py) does the same.
# A folder that cannot be searched is an error (find's message was thrown away, and the build went on
# without the translation). So are two files of the name, on a case-sensitive file system: the first
# that find listed was taken, and the program opens whichever its folder lists first (the player's
# builder stops there too: tools/build_game.py's find).
f=$(find "$2" -maxdepth 1 -iname DSUN_STRINGS.TXT) || { echo "game_strings.sh: $2 could not be searched for a translation" >&2; exit 1; }
[ -n "$f" ] || exit 0
case "$f" in *"
"*) echo "game_strings.sh: more than one DSUN_STRINGS.TXT (one name to DOS, whatever the case); keep one:" >&2; printf '%s\n' "$f" >&2; exit 1;; esac
python3 tools/game_strings.py "$1" "$f"
