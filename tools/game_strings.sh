#!/bin/sh
# game_strings.sh BUILD GAME_DIR: a translation's DSUN_STRINGS.TXT in GAME_DIR (any case) into the
# build folder BUILD, after tools/find_funcs.py and before tools/lift.py (tools/game_strings.py);
# nothing when the game folder has none. The developers' scripts' step: the player's builder
# (tools/build_game.py) does the same.
f=$(find "$2" -maxdepth 1 -iname DSUN_STRINGS.TXT 2>/dev/null | head -1)
[ -n "$f" ] || exit 0
python3 tools/game_strings.py "$1" "$f"
