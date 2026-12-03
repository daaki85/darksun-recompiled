# Dark Sun Recompiled

A static recompilation of SSI's *Dark Sun: Shattered Lands* (1993) for modern
Windows and Linux: the game's own 16-bit DOS code, translated once to C and
compiled natively, on a small emulated PC (DOS, BIOS, VGA, timer, mouse, XMS)
instead of DOSBox. *Wake of the Ravager* (1994) and SSI's party transfer utility run in the same
program, and so do both games with the
[Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) mod built in, its Loader
attached as it is to DOSBox.

**Status: prototype, in play.** Both games play from their intros through the opening areas
(Shattered Lands' arena and slave pens and, with the mod, from a save at the pens' grate into the sewers
as far as the Tari warren; Wake of the Ravager's Tyr, with the mod through the Templar quarter to Kalaobuta's fight),
with FM music (MT-32 with the player's own ROMs, or Gravis UltraSound with their own patches), digital speech and the sequel's CD audio; saves and the mod's dice log
match DOSBox's. Past that is untested. See [docs/STATUS.md](docs/STATUS.md).

![The arena's opening scene, drawn by the recompiled game](docs/img/arena-opening.png)
 See [docs/DESIGN.md](docs/DESIGN.md) for how it works and
[docs/STATUS.md](docs/STATUS.md) for where it stands.

**Linux download (x86-64):** Extract `darksun-recompiled-linux-x64.tar.gz` in your home folder and
start `./darksun-recompiled/dsun`. It uses SDL2 and builds each game locally with Python and GCC.
Ubuntu, Fedora and Steam Deck Desktop Mode setup is in [Installing on Linux](docs/PLAYING.md#installing-on-linux).

**Windows players:** install the games from GOG, unzip
`darksun-recompiled-windows-x64.zip`, double-click `dsun.exe`: it finds the
games and asks which to start (the mod and the party transfer among the
buttons, when they are there). The zip carries none of the games: the first
time it starts each one, it builds it from your own copy, on your computer,
with the builder beside it (a few minutes, once; nothing is downloaded or
sent). [docs/PLAYING.md](docs/PLAYING.md) is the
how-to: what you need, installing on Windows or Linux, starting each game
and the Obsidian Edition, the window and the keys, saves, sound, and what
to do when something goes wrong.

**Translators:** [docs/TRANSLATING.md](docs/TRANSLATING.md): the program's own text from a file,
longer than the English, and 8-bit script text, in both games.

**This repository contains no game data or code, and neither does a release.** You need
the GOG release of the game; everything made from it (the memory image, the generated C, the
program or module built from it) is made on your machine and stays out of git and out of the
release zip (see "Releases" below).

## Building

Needs Python 3, GCC (or MinGW-w64 for Windows), CMake, Ninja and SDL2.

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
and attaches its dice log and window to it (in the mod's main branch
since its pull request 78, after 2.12.3).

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
