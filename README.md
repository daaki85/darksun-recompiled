# Dark Sun Recompiled

SSI's *Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager* (1994), running as
native Windows and Linux programs instead of in DOSBox. The games' own 16-bit DOS code is
translated once to C and compiled for your PC; what is left emulated is the small world around it
(DOS, the BIOS, the VGA, the timer, the mouse, the sound cards). The rules, the dice and the
scripts are the games' own, so saves move back and forth between this program and DOSBox.

![The same street in Tyr at noon and at 11 at night, the party's torch lighting them (Wake of the Ravager with the Obsidian Edition)](docs/img/wide-tyr-day-night.png)

*Wake of the Ravager with the Obsidian Edition: a street in Tyr at noon and at 11 at night, the party's torch lighting them.*

> **No game inside.** This repository and its downloads hold none of either game. The first time
> you start a game, the program builds it on your computer from your own GOG copy (a few minutes,
> once). Nothing is downloaded and nothing is sent anywhere, and the program built from the game
> is never published.

## What it does

- **Both games and the party transfer in one program.** `dsun` finds your GOG installations and
  offers *Shattered Lands*, *Wake of the Ravager* and SSI's transfer utility (taking a party from
  the first game into the second) from one window. The sequel's CD is read from GOG's `game.gog`
  and its music from GOG's OGG tracks.
- **A wide view.** The map fills a 16:9 window around the game's own view, with the interface at
  its usual size in the middle. **The mouse wheel zooms the map** in five steps (2x to 5x, 3x at
  first), and a click on the extra map walks the party there. The inventory, shops, conversations
  and character creation have wide layouts of their own; every other window opens over the
  darkened map. `DS_WIDE=0` brings back the original 4:3 picture.
- **The [Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod**, in both
  games. Unzip the program into the mod's folder and its picker gets two OBSIDIAN EDITION
  buttons; the mod's Loader then starts the game on this program instead of DOSBox, with its kits,
  rules, outfits, shadows, dice log and window as in DOSBox, and the combat log drawn by the
  program at the bottom right of the wide view.
- **Day and night, and lights**, with the mod in both games: the map darkens and colours with the
  game's clock in quarter-hour steps while the interface keeps its colours; rooms and caves dim
  warm at night. A torch in hand, a hooded lantern in its own square or the Eternal Light Coin at
  the neck lights the party, and fires, braziers, wall torches and townsfolk's lanterns light
  their corners of the map. Night changes the rules too: thieves hide better, and races without
  infravision shoot at -2 in the dark. It is a switch in the Loader's Options (**Day and night**,
  on by default; it comes with the mod's next release).
- **Sound** as the games had it: FM music on an emulated OPL3, digital speech and effects through
  an emulated Sound Blaster, and, with your own ROMs or patches, Roland MT-32 or Gravis UltraSound
  music.
- **Reports you can send.** `dsun.log` beside `dsun.exe` says what the program did. With the mod,
  the Loader's **freeze report** reads the program's own status record (where the game's code was,
  whether the window and the game still run) and writes a report by itself when the window stops
  answering, before Windows closes it.
- **Translations.** The program's own text can come from a file, longer than the English, and the
  scripts' text can use 8-bit letters, in both games: [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Status: alpha

Both games play from their intros through the opening areas, checked against DOSBox (the dice, the saves, the fights):
*Shattered Lands*' arena and slave pens and, with the mod, the sewers as far as the Tari warren;
*Wake of the Ravager*'s Tyr and, with the mod, the Templar quarter to Kalaobuta's fight. Past
that is untested and may stop with an error: keep your DOSBox installation, and report what you
find in the [issue tracker](https://github.com/daaki85/darksun-recompiled/issues).
[docs/STATUS.md](docs/STATUS.md) has the details, and [CHANGELOG.md](CHANGELOG.md) what changed.

The [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest) is
0.1.3-alpha (2 December 2026), for Windows. The wide view and zoom, the combat log's panel, day
and night, the freeze report's status record and the Linux download are on `main` and come with
the next release.

![A fight at night in the slave pens, the combat log showing the rolls](docs/img/wide-pens-night-fight.png)

*Shattered Lands with the Obsidian Edition: an ambush at night in the slave pens, a brazier burning, and the combat log showing each roll.*

## Playing

You need *Dark Sun: Shattered Lands* and/or *Wake of the Ravager* from GOG, installed, a 64-bit
Windows 10 or 11 or an x86-64 Linux, and about 150 MB free beside the program. There is no macOS
build.

**Windows:** unzip `darksun-recompiled-windows-x64.zip` somewhere you can write to (not
`C:\Program Files`) and double-click `dsun.exe`. It finds the games and shows a button for each
thing it can start. The first start of each game asks to build it: click **Build it**. The zip
carries a compiler (GCC) for that, so there is nothing else to install. Windows may warn that the
program is unsigned: click **More info**, then **Run anyway**.

**Linux:** extract `darksun-recompiled-linux-x64.tar.gz` in a writable folder and start
`./darksun-recompiled/dsun`. It needs SDL2, Python 3 and GCC; Ubuntu, Fedora and Steam Deck
Desktop Mode setup is in [Installing on Linux](docs/PLAYING.md#installing-on-linux).

**With the Obsidian Edition:** install the mod as its own README says, then unzip this program
**into the mod's folder** (the one with *Start Obsidian Edition.bat*) or next to it, and click a
button marked OBSIDIAN EDITION. The mod's *Start Obsidian Edition.bat* uses this program too once
it is there. The first start with the mod, and the first after a mod update with a new helper,
builds the mod's game first.

[docs/PLAYING.md](docs/PLAYING.md) is the full guide: the first build, starting each game, the
window and its keys (**F11** or **Alt+Enter** for full screen), saves, sound, the mod, and what
to do when something goes wrong.

## Documentation

| Page | What it covers |
|---|---|
| [PLAYING.md](docs/PLAYING.md) | The player's guide |
| [STATUS.md](docs/STATUS.md) | What has been played and checked, game by game |
| [DESIGN.md](docs/DESIGN.md) | How it works: the translation, the builder, the mod, sound |
| [WIDE-SCREENS.md](docs/WIDE-SCREENS.md) | How each screen is drawn in the wide view |
| [TRANSLATING.md](docs/TRANSLATING.md) | Translating the games' text |
| [TEST-SESSION.md](docs/TEST-SESSION.md) | A test session on Windows, and what to send back |
| [RELEASE.md](docs/RELEASE.md) | How a release is made |

## Building from source

For developers; players need none of this. Needs Python 3, GCC (or MinGW-w64 for Windows), CMake, Ninja and SDL2.

```sh
git clone --recursive https://github.com/daaki85/darksun-recompiled
cd darksun-recompiled
tools/apply_patches.sh        # this project's fixes to pcrecomp (patches/pcrecomp)
# the game: innoextract the GOG installer, or copy an installed game folder
innoextract -s -d game/ds1 setup_dark_sun_shattered_lands_1.1_cs_\(28043\).exe
cp -n game/ds1/__support/save/* game/ds1/   # the starting saves GOG's installer puts in place (innoextract doesn't; the game quits at START GAME without them)
python3 tools/build_image.py game/ds1/DSUN.EXE --out build/ds1
python3 tools/find_funcs.py build/ds1
python3 tools/lift.py build/ds1
python3 tools/lift_drivers.py game/ds1/RESOURCE.GFF build/ds1
cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake
./build/cmake/dsun                      # finds game/ds1 (and game/ds2) itself
```

`tools/build_all.sh` runs those steps for every game folder present (and the mod's
build with the mod's folder as its argument), seeding each build with the
entry-point lists the repository keeps in `entries/` (`tools/entries.sh`: the
addresses the finder cannot see statically, found by runs and saved after a
convergence; the mod's lists are kept per helper release, by its md5). The
GitHub workflow (`.github/workflows/build.yml`) does the same and runs the
regression suite, and measures how fast the game runs on Linux and on Windows
(`tools/bench_title.sh`, in the run's summary). It gets the games from the owner's
private repository of GOG installers, read with the secret `INSTALL_FILES_TOKEN` (a
fine-grained token that can only read that repository's contents) and unpacked by
`tools/ci_games.sh`; nothing made from them goes into an artifact.

**Wake of the Ravager** goes through the same steps with `game/ds2` and
`build/ds2` (its starting saves too: `cp -n game/ds2/__support/save/* game/ds2/`), plus its command line and its CD: GOG starts it as `DSUN -W0 -L`,
and its data CD is `game.gog`, a raw MODE2/2352 track (2,048 data bytes at
offset 24 of each 2,352-byte sector). The program unpacks it into
`game/ds2/cd` the first time it starts the game (`runtime/iso.c`) and uses
that folder as drive D:; `tools/cd_extract.py` does the same by hand.

```sh
python3 tools/build_image.py game/ds2/DSUN.EXE --out build/ds2 --args "-W0 -L"
tools/converge.sh build/ds2 build/cmake game/ds2 60
```

**The character transfer utility** (`CHARTRAN.EXE`, in Wake of the Ravager's
folder, which carries a Shattered Lands party into the sequel's roster) is
built in as a third program, tag `ct`. It is LZEXE-packed; `tools/unlzexe.py`
unpacks it, and `build_image.py` takes the plain program (no overlays: its
code segments come from its relocations). It is a text-mode program, so the
runtime draws text mode too (`runtime/vga.c`, with Spleen's 8x16 font from
`third_party/spleen`) and answers the BIOS and DOS console services. Started
with `--transfer`, the program finds both games (or takes `--ds1` and
`--ds2`) and mounts them as the `C:\DSUN` and `C:\RAVAGER` the utility
expects.

```sh
python3 tools/unlzexe.py game/ds2/CHARTRAN.EXE build/chartran/CHARTRAN.EXE
python3 tools/build_image.py build/chartran/CHARTRAN.EXE --out build/ct --original game/ds2/CHARTRAN.EXE
tools/converge.sh build/ct build/cmake game/ds2 12 --transfer --ds1 game/ds1 --ds2 game/ds2 --input "3:key=RET 7:key=A"
```

**One program, both games.** CMake builds every game whose `build/<tag>/gen`
exists into the one `dsun` (the list is `GAME_BUILDS`; each game's symbols
carry its tag, `ds1_`, `ds1o_` and `ds2o_` (the mod's builds), `ds2_` or `ct_`). The program recognises a game folder by
the size of its `DSUN.EXE`: `--game <folder>` names one; without it, the
program looks for `game/ds1` and `game/ds2` beside the current folder and
beside itself, then in `dsun.ini` beside itself, then in GOG's usual
install folders, and last asks with a folder picker (remembering the
answer in `dsun.ini`); it asks with its picker when it finds both games
(or takes `DS_GAME=ds1|ds2`). `--build` defaults to `build/<tag>` beside
the current folder or the program.

Its music is CD audio, read from GOG's `MUSIC/TrackNN.ogg` files in the
game folder through an emulated MSCDEX drive (`runtime/cd.c`).

Its regression cases (`tests/cases/wotr-*.toml`) run with the rest under
`python3 tests/run.py`.

**The Obsidian Edition mod.** `tools/build_mod.sh <mod>/obsidian-edition`
builds Shattered Lands with the mod's patched EXE and its resident helper
into `build/ds1o`, a fourth entry in the one `dsun` (see docs/DESIGN.md,
"The mod"); `dsun --mod <mod>/obsidian-edition` runs it (or `--game
game/ds1 --build build/ds1o --cd <mod>/obsidian-edition/dos`), and the
program finds the mod's folder on its own when it sits in or beside its
own, offering it in the choice box. `tools/build_mod.sh <mod>/obsidian-edition
ravager` does the same for Wake of the Ravager with the mod (`build/ds2o`,
DSUNLOG2.EXE and DSCLOG2.EXE), offered beside it. The mod's Loader starts the program
instead of DOSBox when the program is unzipped into or beside the mod's
folder, or named once with `dsloader launch --recompiled <path to dsun>`,
and attaches its dice log and window to it (since the mod's 2.12.4).

**Releases** carry this project's code and the free tools it builds with, and none of the games:
`tools/setup_mingw_sdl.sh` and `tools/setup_builder_tools.sh` once (TinyCC, NASM and Python for
Windows; the GCC the zip also carries is made on Windows by the workflow, `tools/pack_gcc.sh`), then `tools/package_release.sh` makes `build/release/darksun-recompiled-windows-x64.zip`:
`dsun.exe` with no game linked in, and `builder/`, which makes each game's module
(`build/<tag>/game.dll`) from the player's own copy the first time the program starts that game
(`tools/build_game.py`; docs/DESIGN.md, "Built on the player's machine"). The GitHub workflow
builds that zip on every push, with no game anywhere near it.

**Windows, with the games built in** (a private test build; cross-built from Linux): `tools/setup_mingw_sdl.sh` once, then
`tools/package_windows.sh` makes `build/darksun-recompiled-windows-x64.zip`
with `dsun.exe` and `SDL2.dll`. The translated code is the same; only the
runtime is compiled for Windows.

`--headless --seconds 20 --shots build/shots` runs it without a window and
saves the screen once a second; `--input "3:key=ESC 5:click=160,100"`
scripts keys and clicks. Addresses the game reached that no translated
function covered are written to `build/ds1/misses.txt`; `tools/rebuild.sh`
feeds them back in.

## Credits

- [pcrecomp](https://github.com/sp00nznet/pcrecomp) (MIT): the x86-16
  decoder, the lifter and the CPU model the generated code runs on.
- [OpenDS](https://github.com/VirInvictus/opends) (MIT): the documentation of
  DSUN.EXE's Borland overlay format that `build_image.py` follows.

## License

The project's own code, tools and documentation are under the [MIT license](LICENSE).
That covers nothing of the game: the code translated from `DSUN.EXE` and every file
made from the game are generated on the player's machine from their own copy and are
not part of this repository. The libraries under `third_party/` keep their own
licenses (pcrecomp MIT, Nuked OPL3 LGPL-2.1, Munt LGPL-2.1, stb_vorbis public
domain/MIT, SDL2 zlib, Spleen BSD-2-Clause).

Fan project, not affiliated with or endorsed by SSI, Wizards of the Coast or GOG.
