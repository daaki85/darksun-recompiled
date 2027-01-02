# Dark Sun Recompiled

[![Shattered Lands on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-shattered-lands-ibm-pc-ms-dos)
[![Wake of the Ravager on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-wake-of-the-ravager-ibm-pc-ms-dos)

Dark Sun Recompiled runs SSI's *Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager* (1994) as native
Windows and Linux programs, instead of in DOSBox. It translates each game's DOS code to C once and compiles it for your
PC. The rules, the dice and the scripts are still SSI's.

**Neither game is included**, here or in the downloads: the program builds each one on your computer, from your GOG
copy. To do this it downloads nothing and sends nothing, and the built game stays on your computer.

## Status: alpha

**Both games are only partly playable.** The opening areas of each have been played through and checked against DOSBox.
Past them, only some parts have been tried ([which parts](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)),
so the program may stop with an error. Keep your DOSBox installation, and report what you find in the [issue
tracker](https://github.com/daaki85/darksun-recompiled/issues).

## Start here

You need 64-bit Windows 10 or 11 and a GOG copy of the game you want to play. The [Obsidian
Edition](https://github.com/daaki85/darksun-obsidian-edition) mod comes with the program and needs [**both
games**](docs/PLAYING.md#the-obsidian-edition-needs-both-games), which GOG sells together. Without the mod, one game is enough.

1. **Back up your games.** Copy each game's whole folder, the one with `DSUN.EXE` in it, somewhere safe. The copy must include
   `cloud_saves`, if there is one. The mod [converts *Wake of the Ravager*'s
   saves](docs/PLAYING.md#from-the-mod-to-the-game-without-it) when it starts that game, and the game without the mod can't read them after that.
2. **Download**
   [`darksun-recompiled-windows-x64.zip`](https://github.com/daaki85/darksun-recompiled/releases/latest/download/darksun-recompiled-windows-x64.zip).
3. **Unzip it.** Right-click it, choose **Extract All...**, type `C:\Games` and click **Extract**.
4. **Start it.** Open `C:\Games\darksun-recompiled` and double-click `dsun`. If Windows says "Windows protected your
   PC", click **More info**, then **Run anyway**: the program isn't signed yet. (An antivirus alert that names a threat
   is something else. Don't override it: [report it](https://github.com/daaki85/darksun-recompiled/issues).)
5. **Click a game**, with the mod (OBSIDIAN EDITION) or without it, then **Build it**. The first build takes a few
   minutes, and then the game starts.

**A button says that a game isn't found yet?** Click it, then **Pick folder**, and choose that game's folder, the one with `DSUN.EXE`. Then click the game
again. If you only downloaded GOG's installer, choose **Pick installer** instead: you can [play without installing the
games](docs/PLAYING.md#playing-without-installing-the-games).

**A save slot looks empty, or older than you remember?** Don't save over it. DOSBox and this program can read [different
copies of the same slot](docs/PLAYING.md#where-your-saves-are).

**With the mod**, start a new game to see everything it adds.

More help:

- [Install on Windows, with pictures](docs/PLAYING.md#on-windows)
- [Install on Linux](docs/PLAYING.md#installing-on-linux) (there is no macOS build)
- [Update to a new version](docs/PLAYING.md#updating): unzip it into a new, empty folder, not over the old one
- [Find your saves](docs/PLAYING.md#where-your-saves-are)
- [See what has been played so far](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)
- [Report a problem](docs/PLAYING.md#reporting-a-problem)

**To play the mod in DOSBox instead**, download [the mod
alone](https://github.com/daaki85/darksun-obsidian-edition#start-here). You need only one of the two downloads.

![The same street in Tyr at noon and at 11 at night, the Eternal Light Coin's wide pool of light around the party (Wake of the Ravager with the Obsidian Edition)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-tyr-day-night.png)

*Wake of the Ravager with the Obsidian Edition: the same street in Tyr, at noon on the left and at 11 at night on the
right. The Eternal Light Coin at the leader's neck lights the cobbles around the party. [Open the picture at full
size](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-tyr-day-night.png).*

## What it does

- **Both games in one program**, and the transfer that takes a party from the first game into the second. It finds your
  GOG installations, and reads Wake of the Ravager's CD and music from GOG's files.
- **A wide view.** The map fills a 16:9 window, with the interface at its usual size in the middle. The mouse wheel zooms
  the map, and a click on the extra map walks the party there. The inventory, shops, conversations and, with the mod,
  character creation have wide layouts too. You can [go back to the original 4:3 picture](docs/PLAYING.md#switching-parts-of-it-off).
- **Play with a game controller** in both games: Xbox, PlayStation and most others, and the one built into a handheld.
  [With a controller](docs/PLAYING.md#with-a-controller) says what each button does.
- **The [Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod**, with its kits, rules, outfits, dice
  log and window as in DOSBox, and its combat log drawn over the wide view.
- **Day and night, and lights**, with the mod: the map darkens with the game's clock, and torches, lanterns, fires and
  braziers light the ground around them, in many more colors than the games' 256. Outdoors, shadows follow the clock, and walls stop the
  light. At night thieves hide better, and races without infravision hit an unlit foe less often.
- **Sound** as the games had it: FM music, digital speech and effects and, with ROMs or patches that you supply, Roland MT-32 or
  Gravis UltraSound music.
- **Reports you can send.** The program writes [a log](docs/PLAYING.md#where-the-logs-are) of what it did. With the mod, the
  Loader also writes a report when the game freezes.
- **Translations** of the games' text, in both games: [docs/TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).

## What's new

The [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest) is the 0.3.9 alpha, made for Obsidian
Edition 3.0.9. With the mod, you can see the map in 3D, and the last battle of Wake of the Ravager no longer closes the program
([its notes](https://github.com/daaki85/darksun-recompiled/blob/main/docs/releases/v0.3.9-alpha.md)).

[docs/releases](https://github.com/daaki85/darksun-recompiled/tree/main/docs/releases) has the notes of the earlier
releases, and [CHANGELOG.md](https://github.com/daaki85/darksun-recompiled/blob/main/CHANGELOG.md) lists every change.

![The party fighting a slig in Draj's arena at night, under the blue night light, the combat log showing the rolls](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-arena-night-fight.png)

*Shattered Lands with the Obsidian Edition: in Draj's arena at night, the combat log shows how a slig hit Cilla, and how hard.*

## Documentation

For players: [the player's guide](docs/PLAYING.md) has everything, from installing to saves, sound and controllers.

For testers and translators:

- [Run a test session on Windows](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TEST-SESSION.md)
- [Check the mouse pointer](https://github.com/daaki85/darksun-recompiled/blob/main/docs/POINTER-TESTS.md)
- [Translate the games' text](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md)

For contributors:

- [Build the program from source](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md)
- [Understand how it works](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md)
- [See how the wide view draws each screen and both games' maps](https://github.com/daaki85/darksun-recompiled/blob/main/docs/WIDE-SCREENS.md)
- [Read the measurements and investigations](https://github.com/daaki85/darksun-recompiled/blob/main/docs/research/README.md)
- [See what comes next](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAN.md)
- [Make a release](https://github.com/daaki85/darksun-recompiled/blob/main/docs/RELEASE.md)

## Building from source

[docs/BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md) has the steps: Python 3, GCC (or MinGW-w64), CMake, Ninja
and SDL2, your copy of the games, and `tools/build_all.sh` (with `tools/build_mod.sh` for the
Obsidian Edition). Everything made from the games stays under `game/` and `build/`, out of git and
out of every release.

## Made with AI

This project is written with AI assistance: its code, tools and documentation are written with
Claude, Anthropic's AI model, and checked against the games running in DOSBox. Codex, OpenAI's
coding model, reviews its pull requests and has reported many issues; many fixes in the changelog
came from its reviews. It also drew the stone look of the picker, the build window and the program's
messages. The project's maintainer directs the work, plays the builds and
decides what goes in.

## Credits

- [pcrecomp](https://github.com/sp00nznet/pcrecomp) (MIT): the x86-16
  decoder, the lifter and the CPU model the generated code runs on.
- [OpenDS](https://github.com/VirInvictus/opends) (MIT): the documentation of
  DSUN.EXE's Borland overlay format that `build_image.py` follows, the GFF archive format
  `tools/gff.py` reads, and the function names a build can take as comments (`tools/syms.py`).
- [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3) (LGPL-2.1): the FM chip's emulation.
- [Munt](https://github.com/munt/munt)'s mt32emu (LGPL-2.1): the Roland MT-32, with ROMs that the
  player supplies.
- [stb_vorbis](https://github.com/nothings/stb) (public domain or MIT): Wake of the Ravager's
  OGG music tracks.
- [SDL2](https://www.libsdl.org/) (zlib): the window, the sound output and the input.
- [Spleen](https://github.com/fcambus/spleen) (BSD-2-Clause): the 8x16 font of the transfer
  utility's text screen.
- The HD-2D view, its drawing code and the program that cuts the areas for it (`runtime/wide_hd2d.c`, `wide_hd2d.h`, `wide_hd2d_shaders.h`,
  `tools/hd2d/`), are by ElWardoLoco, Preserver Engine project ([MIT](https://github.com/daaki85/darksun-recompiled/blob/main/tools/hd2d/LICENSE)).
- The builders carry [NumPy](https://numpy.org/) 1.26.4 (BSD-3-Clause), which that program uses.
- The Windows release's builder carries [TinyCC](https://github.com/TinyCC/tinycc) (LGPL-2.1),
  [NASM](https://www.nasm.us/) (BSD-2-Clause), Python 3 (python-build-standalone, PSF license),
  [innoextract](https://constexpr.org/innoextract/) (zlib) and
  MSYS2's MinGW-w64 GCC (GPL-3, with GCC's runtime library exception); the Linux release's builder
  carries TinyCC, NASM, innoextract, Python 3 (python-build-standalone, PSF license), Ubuntu 22.04's GCC 11 and
  binutils (GPL-3, with GCC's runtime library exception), glibc's headers and start files
  (LGPL-2.1), and the libstdc++ and libgcc runtime libraries; the AppImage carries the MIT AppImage
  runtime. Each comes with its license and says where its source is.
- [DOSBox](https://www.dosbox.com/) 0.74, the emulator GOG sells both games in: the reference
  everything is checked against. The sound levels follow the rules of its mixer. We read those
  rules in its source, measured them in DOSBox and wrote new code for them (`runtime/opl.c`, `runtime/sb.c`).

## License

The project's code, tools and documentation are under the [MIT license](LICENSE), and so is
the artwork of the picker, the build window and the messages (the stone frame, jewel, horizon,
lettering, buttons and markers), which the program draws itself (`runtime/desert.h`, `runtime/picker.c`).
That covers nothing of the game: the code translated from `DSUN.EXE` and every file
made from the game are generated on the player's machine from their copy and are
not part of this repository. The libraries under `third_party/` keep their
licenses (pcrecomp MIT, Nuked OPL3 LGPL-2.1, Munt LGPL-2.1, stb_vorbis public
domain/MIT, SDL2 zlib, Spleen BSD-2-Clause).

Fan project, not affiliated with or endorsed by SSI, Wizards of the Coast or GOG.
