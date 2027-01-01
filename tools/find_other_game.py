#!/usr/bin/env python3
"""find_other_game.py: does the mod's Loader find the game that isn't played by itself?

    python find_other_game.py MOD PLAYED

The Obsidian Edition needs both games. dsun's picker asks for the missing one in a box that takes GOG's installer too
(runtime/main.c, ask_other_game), where the Loader's question takes a folder alone. But the Loader looks in more places:
the folder in its settings and those beside the game played. So the picker asks here first. MOD: the folder of the
mod whose Loader will run. PLAYED: the folder of the game to be played.

Exit code: 3 when the Loader doesn't find the other game, 0 when it does or when it can't be told (a mod too old to
say): the Loader then starts, and asks by itself. Nothing is written.
"""
import sys

NOT_FOUND = 3  # (main.c's OTHER_NOT_FOUND)


def main(mod, played):
    sys.dont_write_bytecode = True  # (the mod's folder keeps the files it came with)
    sys.path.insert(0, mod)
    try:
        from dsloader import bothgames, ravager
        other = bothgames.SL if ravager.is_wotr_dir(played) else bothgames.WOTR
        return 0 if bothgames.find(other, played) else NOT_FOUND
    except Exception as e:  # noqa: BLE001 (another mod's Loader may fail in any way)
        print(f"find_other_game.py: {type(e).__name__}: {e}", file=sys.stderr)
        return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
