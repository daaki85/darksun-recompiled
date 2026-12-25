# Dark Sun Recompiled

[![Shattered Lands on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-shattered-lands-ibm-pc-ms-dos)
[![Wake of the Ravager on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-wake-of-the-ravager-ibm-pc-ms-dos)

Dark Sun Recompiled runs SSI's *Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the
Ravager* (1994) as native Windows and Linux programs, instead of in DOSBox. It translates the games'
16-bit DOS code to C once and compiles it for your PC. What it still emulates is the small world
around the games: DOS, the BIOS, the VGA, the timer, the mouse and the sound cards. The rules, the
dice and the scripts are still SSI's, so a game's saves load in this program and in DOSBox alike.

**Playing Obsidian Edition 2.22.0? Use 0.3.0 alpha or newer.** 0.2.7 and older can't play it: update this program
together with the mod.

Switching from DOSBox, or turning the Obsidian Edition off? Back up your saves first, and read
[which copy each engine reads](docs/PLAYING.md#switching-engines-or-the-mod) and when Wake of the
Ravager's saves need converting back.

![The same street in Tyr at noon and at 11 at night, the Eternal Light Coin's wide pool of light around the party (Wake of the Ravager with the Obsidian Edition)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-tyr-day-night.png)

*Wake of the Ravager with the Obsidian Edition: a street in Tyr at noon and at 11 at night, where the Eternal Light
Coin at the leader's neck lights the cobbles around the party and the corner of the house beside it.*

> **Bring your own GOG copy.** Neither game is included in this repository or its downloads. The
> first time you start each game, the program builds it on your computer from your GOG copy; it
> usually takes a few minutes. Nothing is downloaded and nothing is sent anywhere, and the program
> built from the game is never published.

## What it does

- **Both games and the party transfer in one program.** `dsun` finds your GOG installations and
  offers *Shattered Lands*, *Wake of the Ravager* and the party transfer (taking a party from
  the first game into the second: with the Obsidian Edition its Loader's, which keeps the mod's
  items, besides SSI's own utility) from one window. The sequel's CD is read from GOG's `game.gog`
  and its music from GOG's OGG tracks.
- **A wide view.** The map fills a 16:9 window around the game's own view, with the interface at
  its usual size in the middle. **The mouse wheel zooms the map** in five steps (2x to 5x, 3x at
  first), and a click on the extra map walks the party there. The inventory, shops and
  conversations have wide layouts of their own, and so, with the mod, does character creation.
  Its board picks a new character's spells, psionic powers and weapon specialties in the game's
  own windows before DONE. Every other window opens over the darkened map. The pointer is drawn
  at the mouse over everything, the combat log included, and a shop's wide shelf names the good
  under it (from 0.3.0). `DS_WIDE=0` brings back the original 4:3 picture.
- **The [Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod**, in both
  games. It comes with the program from 0.3.0, and a copy of your own works too. The picker's two OBSIDIAN EDITION buttons
  start the mod: its Loader starts the game on this program instead of DOSBox, with its kits,
  rules, outfits, shadows, dice log and window as in DOSBox, and the combat log drawn by the
  program at the bottom right of the wide view.
- **Day and night, and lights**, with the mod in both games: the map darkens and colours with the
  game's clock in quarter-hour steps while the interface keeps its colours; rooms and caves dim
  warm at night. A torch in hand, a hooded lantern in its own square or the Eternal Light Coin at
  the neck lights the party, and fires, braziers, wall torches and townsfolk's lanterns light
  their corners of the map. A Lantern of Continual Darkness puts a dark patch round whoever wears it,
  day and night. Night changes the rules too: thieves hide better, and races without
  infravision hit an unlit foe 1 worse by moonlight and 3 worse by starlight, and can't shoot at
  one by starlight. It is a switch in the Loader's Options (**Day and night**,
  on by default; from the mod's 2.21.0).
- **Sound** as the games had it: FM music on an emulated OPL3, digital speech and effects through
  an emulated Sound Blaster, and, with your own ROMs or patches, Roland MT-32 or Gravis UltraSound
  music. Speech, effects and music play as loud as in GOG's DOSBox, and the game menu's SOUND
  EFFECT VOLUME bar works.
- **Reports you can send.** The log says what the program did: `dsun.log` beside `dsun.exe` on
  Windows, the standard error on Linux ([where it goes](docs/PLAYING.md#starting-a-game)). With
  the mod, the Loader's **freeze report** reads the program's own status record (where the game's code was,
  whether the window and the game still run) and writes a report by itself when the window stops
  answering, before Windows closes it.
- **Translations.** The program's own text can come from a file, longer than the English, and the
  scripts' text can use 8-bit letters, in both games: [docs/TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).

## Status: alpha

Both games are partly playable: an alpha, not yet played from start to finish. Each plays from its
intro through the opening areas, checked against DOSBox (the dice, the saves, the fights):
*Shattered Lands*' arena and slave pens and, with the mod, the sewers as far as the Tari warren;
*Wake of the Ravager*'s Tyr and, with the mod, the Templar quarter to Kalaobuta's fight. Past
that is untested and may stop with an error: keep your DOSBox installation, and report what you
find in the [issue tracker](https://github.com/daaki85/darksun-recompiled/issues).
[docs/STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md) has the details, and [CHANGELOG.md](https://github.com/daaki85/darksun-recompiled/blob/main/CHANGELOG.md) what changed.

The [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest) is
0.3.0-alpha, for Windows and Linux, made for Obsidian Edition 2.22.0 (which needs it): the mod comes with the program, the mod's bigger game menu, world map, Journal and ADD list card work here, the game's window has a Dark Sun title bar, the wide view's pointer and combat log each sit on a layer of their own, and the creation board's pick buttons stand side by side.
0.2.7 took Windows' title bar off the program's windows, opened the calendar from the date on Windows and fixed the wide creation board's pick windows.
0.2.6 brought the Merchants' Calendar and Tyrian birthdays in
the game, the party transfer through the mod's Loader (the mod's items kept), a carved-stone picker and a build window
that shows the real progress, clicks on the wide map no longer lost, and the fixes from Codex's review of the builder
and the runtime. 0.2.5 made the sound as loud as in DOSBox, and had a new
character's spells, psionic powers and weapon specialties picked from the wide creation board. 0.2.3 took the games past DOS's 640 KB. The 0.2.0 alpha was the first with the wide view and the zoom, the combat log's panel, day
and night, the freeze report's status record and the Linux download.

![The party fighting sligs and a screamer beetle in Draj's arena at night, under the blue night light, the combat log showing the rolls](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-arena-night-fight.png)

*Shattered Lands with the Obsidian Edition: the party fights a bout in Draj's arena just after 11 at night, under the
open sky, so the sand and the walls take the night's blue. The combat log, in its Detail mode, shows the rolls: a
slig claws K'ratchek the thri-kreen for 2, then misses with its next attack (d20 = 12, it needed 17).*

## Playing

You need *Dark Sun: Shattered Lands* and/or *Wake of the Ravager* from GOG, installed, a 64-bit
Windows 10 or 11 or an x86-64 Linux, and about 150 MB free beside the program, as much again or more with
the Obsidian Edition. There is no macOS build. Back up your saves first: this is an [alpha](#status-alpha).

**Windows** ([the steps with pictures](docs/PLAYING.md#on-windows)):

1. Download `darksun-recompiled-windows-x64.zip` from the
   [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest).
2. Right-click it, choose **Extract All...**, type `C:\Games` and click **Extract** (any folder you can
   write to, but not `C:\Program Files`).
3. Open `C:\Games\darksun-recompiled` and double-click `dsun`. If Windows says "Windows protected
   your PC" (the program isn't signed; it is not a virus warning): **More info**, then **Run anyway**.
4. Click a game. The first time, click **Build it** and wait a few minutes while it builds the game
   from your copy. Then the game starts; next time it starts at once.

A game that says *Not found yet*: click it and choose the game's folder (the one with `DSUN.EXE`).
If an antivirus program names a threat, don't override it: report it in the
[issue tracker](https://github.com/daaki85/darksun-recompiled/issues) with the release's version,
the antivirus program and the alert's exact name.

**With the Obsidian Edition:** click a game marked OBSIDIAN EDITION. From 0.3.0
[the mod comes with this program](docs/PLAYING.md#the-obsidian-edition-that-comes-with-it), so there is
nothing else to install. To play a copy of the mod you installed yourself (0.2.7 and earlier need one), extract
the zip **into the mod's folder** (the one with *Start Obsidian Edition.bat*) instead of `C:\Games`
([with pictures](docs/PLAYING.md#with-the-obsidian-edition-mod)).

**Linux:** download `darksun-recompiled-linux-x64.tar.gz` and follow [Installing on
Linux](docs/PLAYING.md#installing-on-linux). From 0.3.0 the download carries all it needs, with the Obsidian
Edition or without it, and there is a `darksun-recompiled-linux-x64.AppImage` too. 0.2.7 and earlier need SDL2,
Python 3 and GCC installed first, and NASM and Tkinter for the Obsidian Edition (the commands are there).

[docs/PLAYING.md](docs/PLAYING.md) is the full guide: the first build, starting each game, the
window, its stone title bar and its keys (**F11** or **Alt+Enter** for full screen), saves, sound, the mod, and what
to do when something goes wrong.

## Documentation

| Page | What it covers |
|---|---|
| [PLAYING.md](docs/PLAYING.md) | The player's guide |
| [BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md) | Building it from source |
| [STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md) | What has been played and checked, game by game |
| [PLAN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAN.md) | What comes next, phase by phase |
| [DESIGN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md) | How it works: the translation, the builder, the mod, sound |
| [WIDE-SCREENS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/WIDE-SCREENS.md) | How each screen is drawn in the wide view |
| [POINTER-TESTS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/POINTER-TESTS.md) | The tools that test the mouse pointer in the wide view |
| [TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md) | Translating the games' text |
| [TEST-SESSION.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TEST-SESSION.md) | A test session on Windows, and what to send back |
| [RELEASE.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/RELEASE.md) | How a release is made |
| [research/](https://github.com/daaki85/darksun-recompiled/blob/main/docs/research/README.md) | The measurements and investigations behind the design |

## Building from source

[docs/BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md) has the steps: Python 3, GCC (or MinGW-w64), CMake, Ninja
and SDL2, your own copy of the games, and `tools/build_all.sh` (with `tools/build_mod.sh` for the
Obsidian Edition). Everything made from the games stays under `game/` and `build/`, out of git and
out of every release.

## Made with AI

This project is written with AI assistance: its code, tools and documentation are written with
Claude, Anthropic's AI model, and checked against the games running in DOSBox. Codex, OpenAI's
coding model, reviews its pull requests and has reported many issues; many fixes in the changelog
came from its reviews. It also drew the stone look of the picker, the build window and the program's
messages. Its maintainer directs the work, plays the builds and
decides what goes in.

## Credits

- [pcrecomp](https://github.com/sp00nznet/pcrecomp) (MIT): the x86-16
  decoder, the lifter and the CPU model the generated code runs on.
- [OpenDS](https://github.com/VirInvictus/opends) (MIT): the documentation of
  DSUN.EXE's Borland overlay format that `build_image.py` follows, the GFF archive format
  `tools/gff.py` reads, and the function names a build can take as comments (`tools/syms.py`).
- [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3) (LGPL-2.1): the FM chip's emulation.
- [Munt](https://github.com/munt/munt)'s mt32emu (LGPL-2.1): the Roland MT-32, with the
  player's own ROMs.
- [stb_vorbis](https://github.com/nothings/stb) (public domain or MIT): Wake of the Ravager's
  OGG music tracks.
- [SDL2](https://www.libsdl.org/) (zlib): the window, the sound output and the input.
- [Spleen](https://github.com/fcambus/spleen) (BSD-2-Clause): the 8x16 font of the transfer
  utility's text screen.
- The Windows release's builder carries [TinyCC](https://github.com/TinyCC/tinycc) (LGPL-2.1),
  [NASM](https://www.nasm.us/) (BSD-2-Clause), Python 3 (python-build-standalone, PSF licence) and
  MSYS2's MinGW-w64 GCC (GPL-3, with GCC's runtime library exception); the Linux release's builder
  carries TinyCC, Python 3 (python-build-standalone, PSF licence), Ubuntu 22.04's GCC 11 and
  binutils (GPL-3, with GCC's runtime library exception), glibc's headers and start files
  (LGPL-2.1), and the libstdc++ and libgcc runtime libraries; the AppImage carries the MIT AppImage
  runtime. Each with its licence and where its source is.
- [DOSBox](https://www.dosbox.com/) 0.74, the emulator GOG sells both games in: the reference
  everything is checked against. The sound levels follow its mixer's rules, read from its
  source and measured on it, and written anew here (`runtime/opl.c`, `runtime/sb.c`).

## License

The project's own code, tools and documentation are under the [MIT license](LICENSE), and so is
the artwork of the picker, the build window and the messages (the stone frame, jewel, horizon,
lettering, buttons and markers), which the program draws itself (`runtime/desert.h`, `runtime/picker.c`).
That covers nothing of the game: the code translated from `DSUN.EXE` and every file
made from the game are generated on the player's machine from their own copy and are
not part of this repository. The libraries under `third_party/` keep their own
licenses (pcrecomp MIT, Nuked OPL3 LGPL-2.1, Munt LGPL-2.1, stb_vorbis public
domain/MIT, SDL2 zlib, Spleen BSD-2-Clause).

Fan project, not affiliated with or endorsed by SSI, Wizards of the Coast or GOG.
