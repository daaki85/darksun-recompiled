# Dark Sun Recompiled

SSI's *Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager* (1994) as one
native program for Windows and Linux. You don't need DOSBox to run them.

The games' own 16-bit DOS code is translated to C and compiled on your computer, from your own
GOG copy, the first time you start each game. What stays emulated is the small PC around the game
(DOS, the BIOS, the VGA, the timer, the mouse and the sound card). The game itself plays its own
rules with its own dice, and nothing in it has been rewritten. SSI's party transfer utility runs in
the same program. So do both games with the
[Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod.

![The arena's opening scene, drawn by the recompiled game](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/arena-opening.png)

**Status: alpha.** The [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest)
is 0.1.3, made for Obsidian Edition 2.20.3. The opening of each game has been played and checked
against DOSBox:

- **Shattered Lands:** the intro, character creation, the arena and the slave pens. With the mod,
  it has also been played through the sewers as far as the Tari warren.
- **Wake of the Ravager:** Tyr. With the mod, it has also been played through the Templar quarter
  to Kalaobuta's fight.

Past that, nothing is tested yet, and the game may stop with an error. Keep your DOSBox install:
saves work in both. What has been played, and on which build, is in
[STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md).

## What it does

- **A wide view** *(on the main branch since 4 December 2026; it arrives in the next release)*.
  Both games show a 16:9 map with the game's interface in the middle. The mouse wheel zooms the map
  from 2x to 5x, and the program remembers the zoom. A click on the extra map walks the party there.
  The inventory, the shops and conversations have wide layouts, and every other window opens over
  the darkened map. Set `DS_WIDE=0` for the original 4:3 picture.
- **The window.** You can resize it, and the program remembers its size. **F11** or **Alt+Enter**
  switches to full screen.
- **Sound.** FM music, digital speech, and *Wake of the Ravager*'s CD music from GOG's OGG files.
  You can also use Roland MT-32 music with your own ROMs, or Gravis UltraSound music with your own
  patches.
- **Saves.** They are the same files DOSBox writes, so a game saved here loads in DOSBox, and the
  other way round.
- **Party transfer.** It carries a *Shattered Lands* party into *Wake of the Ravager*, from the
  same window that starts the games.
- **Translations.** A `DSUN_STRINGS.TXT` beside the game replaces the program's own text, and a
  translation may be longer than the English. See
  [TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).

## Playing on Windows

1. Install the games from GOG.
2. Download `darksun-recompiled-windows-x64.zip` from
   [Releases](https://github.com/daaki85/darksun-recompiled/releases/latest). Unzip it to any
   folder you can write to.
3. Double-click `dsun.exe`. It finds the games and shows a button for each thing it can start.
4. The first time you start a game, click **Build it**. The program builds that game from your
   copy with the compiler that comes in the zip. This takes a few minutes, once, and nothing is
   downloaded or sent anywhere.

You need Windows 10 or 11 (64-bit) and about 150 MB of free space. The program isn't signed, so
Windows may say it "protected your PC". If it does, click **More info**, then **Run anyway**.

## Playing on Linux

There is no Linux download in a release yet. CI builds one, and it comes with the next release.
Until then, build the program from source (below). The packages it needs on Ubuntu, Fedora and the
Steam Deck are in
[Installing on Linux](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAYING.md#installing-on-linux).
Nobody has played it on Steam Deck hardware yet.

## With the Obsidian Edition

Unzip the release into the mod's folder (the one with *Start Obsidian Edition.bat*), or next to
it. Then click a button marked **OBSIDIAN EDITION**. The mod's Loader prepares the mod's files and
starts the game on this program. It brings its dice log, its window and the mod's texts for the
wide screens. The Loader needs Python, and *Start Obsidian Edition.bat* offers to install it. The
mod's *Start Obsidian Edition.bat* also uses this program when it sits in or beside the mod's
folder. Each release's notes name the mod release it was made for.

[PLAYING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAYING.md) is the full
guide. It covers the first start, the keys, saves, sound, the mod, and what to do when something
goes wrong.

## No game inside

This repository holds none of the games' code or data, and neither does a release. `dsun.exe`
ships with no game linked in, and the release check refuses a zip with one. Everything made from
the games (the memory image, the generated C, the built module) is made on your computer from your
own copy, and stays there.

## Building from source

```sh
git clone --recursive https://github.com/daaki85/darksun-recompiled
cd darksun-recompiled
tools/apply_patches.sh
# put your GOG games in game/ds1 and game/ds2 (an installed folder, or innoextract's output)
tools/build_all.sh                      # add the mod's obsidian-edition folder to build it too
./build/cmake/dsun
```

You need Python 3, GCC (or MinGW-w64), CMake, Ninja and SDL2, plus NASM for the mod.
[BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md) has each
step, Wake of the Ravager's CD, the transfer utility, the mod's builds and how releases are made.

## Documentation

- [PLAYING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAYING.md): the
  players' guide.
- [STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md): what has
  been played, and the known problems.
- [CHANGELOG.md](https://github.com/daaki85/darksun-recompiled/blob/main/CHANGELOG.md): what
  changed, and when.
- [DESIGN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md): how it
  works inside.
  [WIDE-SCREENS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/WIDE-SCREENS.md):
  how the wide view is drawn.
- [BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md) and
  [RELEASE.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/RELEASE.md): building
  the program and making a release.
- [TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md):
  for translators.

## Credits

- [pcrecomp](https://github.com/sp00nznet/pcrecomp) (MIT): the x86-16 decoder, the lifter and the
  CPU model the generated code runs on.
- [OpenDS](https://github.com/VirInvictus/opends) (MIT): the documentation of DSUN.EXE's Borland
  overlay format, which `build_image.py` follows.

## Licence

This project's own code, tools and documentation are under the
[MIT licence](https://github.com/daaki85/darksun-recompiled/blob/main/LICENSE). That covers
nothing of the games. The code translated from `DSUN.EXE`, and every file made from the games, is
generated on the player's computer from their own copy and is not part of this repository. The
libraries under `third_party/` keep their own licences: pcrecomp is MIT, Nuked OPL3 and Munt are
LGPL-2.1, stb_vorbis is public domain or MIT, SDL2 is zlib, and Spleen is BSD-2-Clause.

This is a fan project. It is not affiliated with or endorsed by SSI, Wizards of the Coast or GOG.
