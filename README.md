# Dark Sun Recompiled

[![Shattered Lands on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-shattered-lands-ibm-pc-ms-dos)
[![Wake of the Ravager on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/dark-sun-wake-of-the-ravager-ibm-pc-ms-dos)

Dark Sun Recompiled runs SSI's *Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager* (1994) as native
Windows and Linux programs, instead of in DOSBox. It translates each game's DOS code to C once and compiles it for your
PC. The rules, the dice and the scripts are still SSI's.

**Neither game is included**, here or in the downloads: the program builds each one on your computer, from your own GOG
copy. To do this it downloads nothing and sends nothing, and the built game stays on your computer.

## Status: alpha

**Both games are only partly playable.** The opening areas of each have been played through and checked against DOSBox.
Past them, only some parts have been tried ([which parts](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)),
so the program may stop with an error. Keep your DOSBox installation, and report what you find in the [issue
tracker](https://github.com/daaki85/darksun-recompiled/issues).

## Start here

You need 64-bit Windows 10 or 11 and your games from GOG, installed. The [Obsidian
Edition](https://github.com/daaki85/darksun-obsidian-edition) mod comes with the program and needs **both games**, which
GOG sells together. Without the mod, one game is enough.

1. **Back up your games.** Copy each game's whole folder, the one with `DSUN.EXE` and your saves in it, somewhere safe.
2. **Download**
   [`darksun-recompiled-windows-x64.zip`](https://github.com/daaki85/darksun-recompiled/releases/latest/download/darksun-recompiled-windows-x64.zip).
3. **Unzip it.** Right-click it, choose **Extract All...**, type `C:\Games` and click **Extract**.
4. **Start it.** Open `C:\Games\darksun-recompiled` and double-click `dsun`. If Windows says "Windows protected your
   PC", click **More info**, then **Run anyway**: the program isn't signed yet. (An antivirus alert that names a threat
   is something else. Don't override it: [report it](https://github.com/daaki85/darksun-recompiled/issues).)
5. **Click a game**, with the mod (OBSIDIAN EDITION) or without it, then **Build it**. The first start takes a few
   minutes. If a button says a game isn't found yet, click it, choose that game's folder, then click the game again.

With the mod, start a new game. An old save loads, but it lacks some of what the mod adds. The player's guide has [the steps with
pictures](docs/PLAYING.md#on-windows). **On Linux**, download
[`darksun-recompiled-linux-x64.tar.gz`](https://github.com/daaki85/darksun-recompiled/releases/latest/download/darksun-recompiled-linux-x64.tar.gz)
and follow [Installing on Linux](docs/PLAYING.md#installing-on-linux). There is no macOS build.

**To play the mod in DOSBox instead**, download [the mod
alone](https://github.com/daaki85/darksun-obsidian-edition#start-here). You need only one of the two downloads. Don't
unzip one inside the other. **The mod in DOSBox and this program may read different copies of the same save slot**
([which copy each reads](docs/PLAYING.md#switching-engines-or-the-mod)). Back up both games again before you change from
one to the other.

**Updating?** Unzip the new version into a folder of its own, not over the old one: `C:\Games\Recompiled-0.3.4`, say,
with your old mod folder still in `C:\Games`. When you click a game marked OBSIDIAN EDITION, the program asks about the
old folder. **New version** first copies your options, Journal, named saves and own maps over. If it doesn't ask, [copy
them yourself](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#updating).
The mod's 3.0.0 needs 0.3.0 or newer of this program. The title bar of the mod's Loader shows which version you are
playing.

![The same street in Tyr at noon and at 11 at night, the Eternal Light Coin's wide pool of light around the party (Wake of the Ravager with the Obsidian Edition)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-tyr-day-night.png)

*Wake of the Ravager with the Obsidian Edition: a street in Tyr at noon and at 11 at night, where the Eternal Light
Coin at the leader's neck lights the cobbles around the party and the corner of the house beside it.*

## What it does

- **Both games in one program**, and the transfer that takes a party from the first game into the second. It finds your
  GOG installations, and reads Wake of the Ravager's CD and music from GOG's files.
- **A wide view.** The map fills a 16:9 window, with the interface at its usual size in the middle. The mouse wheel zooms
  the map, and a click on the extra map walks the party there. The inventory, shops, conversations and, with the mod,
  character creation have wide layouts of their own. `DS_WIDE=0` brings back the original 4:3 picture.
- **Play with a game controller** in both games, from 0.3.0: Xbox, PlayStation and most others, and a handheld's own.
  [With a controller](docs/PLAYING.md#with-a-controller) says what each button does.
- **The [Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod**, with its kits, rules, outfits, dice
  log and window as in DOSBox, and its combat log drawn over the wide view.
- **Day and night, and lights**, with the mod: the map darkens with the game's clock, and torches, lanterns, fires and
  braziers light the ground around them, in many more
  colors than the games' 256. At night thieves hide better, and races without infravision hit an unlit foe less
  often.
- **Sound** as the games had it: FM music, digital speech and effects and, with your own ROMs or patches, Roland MT-32 or
  Gravis UltraSound music.
- **Reports you can send.** `dsun.log` beside `dsun.exe` says what the program did (on Linux, [the standard
  error](docs/PLAYING.md#starting-a-game)). With the mod, the Loader writes a report when the game freezes.
- **Translations** of the games' text, in both games: [docs/TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).

## What's new

The [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest) is the 0.3.4 alpha, made for Obsidian
Edition 3.0.4. With the mod, both games have softer light, richer colors on the map and new shines for magic items, and
Wake of the Ravager's map is lighter. A full disk no longer costs you a save, and small things are easier to click ([its notes](https://github.com/daaki85/darksun-recompiled/blob/main/docs/releases/v0.3.4-alpha.md)).

What 0.3.0 brought:

- The mod comes with the program, and so does the Python it needs.
- Both games can be played with a game controller.
- With the mod, creatures and people move while they stand: wyverns flap their wings, and people breathe and look about.
- The mod's new screens open over the game here too: its game menu, the Journal, a world map to travel by and the
  ADD list with a card of the character.
- Arrows, thrown weapons and spell bolts are seen in flight, and the wide view stays on in fights and when the computer is
  busy.
- The game's window has a Dark Sun title bar.

[Its notes](https://github.com/daaki85/darksun-recompiled/blob/main/docs/releases/v0.3.0-alpha.md) have the rest.
[docs/releases](https://github.com/daaki85/darksun-recompiled/tree/main/docs/releases) has the notes of the earlier
releases. [CHANGELOG.md](https://github.com/daaki85/darksun-recompiled/blob/main/CHANGELOG.md) lists every change.

![The party fighting sligs and a screamer beetle in Draj's arena at night, under the blue night light, the combat log showing the rolls](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/wide-arena-night-fight.png)

*Shattered Lands with the Obsidian Edition: the party fights a bout in Draj's arena just after 11 at night, under the
open sky, so the sand and the walls take the night's blue. The combat log, in its Detail mode, shows the rolls: a
slig claws K'ratchek the thri-kreen for 2, then misses with its next attack (d20 = 12, it needed 17).*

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
  carries TinyCC, NASM, Python 3 (python-build-standalone, PSF licence), Ubuntu 22.04's GCC 11 and
  binutils (GPL-3, with GCC's runtime library exception), glibc's headers and start files
  (LGPL-2.1), and the libstdc++ and libgcc runtime libraries; the AppImage carries the MIT AppImage
  runtime. Each comes with its licence and says where its source is.
- [DOSBox](https://www.dosbox.com/) 0.74, the emulator GOG sells both games in: the reference
  everything is checked against. The sound levels follow the rules of its mixer. We read those
  rules in its source, measured them in DOSBox and wrote our own code for them (`runtime/opl.c`, `runtime/sb.c`).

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
