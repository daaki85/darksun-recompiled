# Building Dark Sun Recompiled from source

**Using a downloaded release?** You need none of this: follow [PLAYING.md](PLAYING.md). The
downloaded program builds either game on its own.

**Building from source?** This page is for you. The repository holds no game data or code: every step
below reads your copy of the games and writes what it makes under `game/` and `build/`, which stay
out of git.

## The steps

**What you need to build one game:**

- *Shattered Lands* in `game/ds1`. *Wake of the Ravager* in `game/ds2` is optional, and brings the party transfer with it.
- Python 3, GCC with its C++ compiler (or MinGW-w64 for Windows), CMake 3.20 or later, Ninja and SDL2.
- innoextract, only to unpack a GOG installer. NASM, only for the Obsidian Edition's helpers.

[The regression suite](#the-regression-suite) needs more: both games, the mod, Python 3.11 or later and Pillow.

### Get the source

```sh
git clone --recursive https://github.com/daaki85/darksun-recompiled
cd darksun-recompiled
mkdir -p game
```

### Get the game, one of two ways

**Copy an installed game.** Copy the whole folder with `DSUN.EXE` in it, and name the copy `game/ds1`:

```sh
cp -r "/path/to/Dark Sun Shattered Lands" game/ds1
```

**Or unpack GOG's installer:**

```sh
innoextract -s -d game/ds1 setup_dark_sun_shattered_lands_1.1_cs_\(28043\).exe
```

### Build and start it

```sh
tools/build_all.sh                      # every game folder present; with the mod: tools/build_all.sh <mod>/obsidian-edition
./build/cmake/dsun                      # finds game/ds1 (and game/ds2) itself
```

`tools/build_all.sh` copies the starting saves into the game's folder (innoextract leaves
them in `__support/save`; the game quits as it starts without them), applies this project's fixes to pcrecomp
(`tools/apply_patches.sh`), and builds each game folder present (and the mod's build with the
mod's folder as its argument).

### The same by hand, for one game

```sh
tools/apply_patches.sh        # this project's fixes to pcrecomp (patches/pcrecomp)
cp -n game/ds1/__support/save/* game/ds1/   # the starting saves
python3 tools/build_image.py game/ds1/DSUN.EXE --out build/ds1
sh tools/entries.sh seed build/ds1      # the entry-point lists the repository keeps (entries/ds1)
python3 tools/find_funcs.py build/ds1
sh tools/game_strings.sh build/ds1 game/ds1   # a translation's DSUN_STRINGS.TXT, when the game's folder has one
python3 tools/lift.py build/ds1
python3 tools/lift_drivers.py game/ds1/RESOURCE.GFF build/ds1
cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake
```

The seed step gives the finder the entry-point lists the repository keeps in `entries/`
(`tools/entries.sh`: the addresses the finder cannot see statically, found by runs and saved after
a convergence; the mod's lists are kept per helper release, by its md5). The translation step
does nothing without a translation ([TRANSLATING.md](TRANSLATING.md)). The
GitHub workflow (`.github/workflows/build.yml`) does the same and runs the
regression suite, and measures how fast the game runs on Linux and on Windows
(`tools/bench_title.sh`, in the run's summary). It gets the games from the owner's
private repository of GOG installers, read with the secret `INSTALL_FILES_TOKEN` (a
fine-grained token that can only read that repository's contents) and unpacked by
`tools/ci_games.sh`; nothing made from them goes into an artifact.

## Wake of the Ravager

The sequel goes through the same steps with `game/ds2` and
`build/ds2` (its starting saves too: `cp -n game/ds2/__support/save/* game/ds2/`), plus its command line and its CD: GOG starts it as `DSUN -W0 -L`,
and its data CD is `game.gog`, a raw MODE2/2352 track (2,048 data bytes at
offset 24 of each 2,352-byte sector). The program unpacks it into
`game/ds2/cd` the first time it starts the game (`runtime/iso.c`) and uses
that folder as drive D:; `tools/cd_extract.py` does the same by hand (it needs `7z`). Its music is CD audio,
read from GOG's `MUSIC/TrackNN.ogg` files through an emulated MSCDEX drive (`runtime/cd.c`), and
its regression cases (`tests/cases/wotr-*.toml`) run with the rest of the regression suite.

```sh
python3 tools/build_image.py game/ds2/DSUN.EXE --out build/ds2 --args "-W0 -L"
tools/converge.sh build/ds2 build/cmake game/ds2 60
```

`tools/converge.sh` ends with exit status 0 only when the list has converged: a round found no new
address, and its run ended well (exit code 0). A run that fails and finds no new address (the program
could not start, or fell over) stops it with 1, since such a run has no miss in its log either. Rounds
that each found a new address, the last of them too (6, or `ROUNDS`), end it with 2: run it again.

## The character transfer utility

The utility (`CHARTRAN.EXE`, in Wake of the Ravager's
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
mkdir -p build/chartran
python3 tools/unlzexe.py game/ds2/CHARTRAN.EXE build/chartran/CHARTRAN.EXE
python3 tools/build_image.py build/chartran/CHARTRAN.EXE --out build/ct --original game/ds2/CHARTRAN.EXE
EXIT=211 tools/converge.sh build/ct build/cmake game/ds2 12 --transfer --ds1 game/ds1 --ds2 game/ds2 --input "3:key=RET 7:key=A"
```

`EXIT=211` names the exit code a good run of the utility ends with: its own, once it has written the
party, which the program passes on. It needs a Shattered Lands save in `game/ds1` for `A` to pick (the
suite's is `tests/ref/arena.sav`, put there as `SAVE02.SAV`): with none the utility ends with 0, having
written nothing, and the run is no clean round.

## The regression suite

The suite needs Python 3.11 or later (its cases are read with `tomllib`) and Pillow (for the screenshot checks): `python3 -m pip install Pillow`, or your
system's package (`python3-pil` on Debian and Ubuntu, as CI installs it). To check one game after a build, name one case. This one plays the intro of
*Shattered Lands* and needs only that game's build:

```sh
python3 tests/run.py intro
```

The whole suite also needs *Wake of the Ravager* and both games built with the mod. Each case plays in its own copy of the game folders, so the
saves, rosters and other files in `game/` are left as they were, even when a case fails:

```sh
python3 tests/run.py            # every case (-j 4: four side by side; a name or names: those alone)
```

The mod's cases need its `obsidian-edition` folder: name it in `DS_MOD` (the default is
`../daaki85/darksun-obsidian-edition/obsidian-edition`). `DS_TEST_JOBS=4` is the same as `-j 4`, and `--part 2/3` runs the
second of three parts, as the workflow's machines share the suite.

## One program, both games

CMake builds every game whose `build/<tag>/gen` exists into one `dsun` (the list is `GAME_BUILDS`). The tags are `ds1` and `ds2` for the two games,
`ds1o` and `ds2o` for the same games with the mod, and `ct` for the transfer utility. Each game's symbols begin with its tag.

The program recognizes a game folder by the size of its `DSUN.EXE`. `--game <folder>` names one. Without it, the program looks in the
places [PLAYING.md](PLAYING.md#where-it-looks-for-the-games) lists (`game/ds1` and `game/ds2` first) and shows its picker. `DS_GAME=ds1|ds2` or
`--headless` skips the picker.

`--build` names the folder of a built game. By default it is `build/<tag>` beside the current folder or the program. A module that `tools/build_game.py`
made, as on a player's computer, is loaded only from `build/<tag>` beside the program, from the checkout the program was built in, or from the `--data`
folder.

## The Obsidian Edition mod

`tools/build_mod.sh <mod>/obsidian-edition` builds Shattered Lands with the mod's patched EXE and its resident helper into `build/ds1o`
([DESIGN.md](DESIGN.md), "The mod"). `tools/build_mod.sh <mod>/obsidian-edition ravager` does the same for Wake of the Ravager (`build/ds2o`,
`DSUNLOG2.EXE` and `DSCLOG2.EXE`). Both become part of the same `dsun`.

To run it, use one of these:

- the picker. It offers the mod's games when the program's folder is inside the mod's, or beside it with the mod's folder named
  `obsidian-edition` or as its release's zip names it;
- `dsun --mod <mod>/obsidian-edition`, which starts the mod's files without its Loader (or `--game game/ds1 --build build/ds1o --cd
  <mod>/obsidian-edition/dos`);
- the mod's Loader. It starts this program instead of DOSBox when the program is unzipped into or beside the mod's folder, or named once with
  `dsloader launch --recompiled <path to dsun>`, and attaches its dice log and window to it.

## Releases

Releases carry this project's code and the free tools it builds with, and none of the games. [RELEASE.md](RELEASE.md#what-is-shipped) lists what is in
each, and the GitHub workflow builds them. By hand, from Linux:

1. `tools/setup_mingw_sdl.sh` and `tools/setup_builder_tools.sh`, once. They fetch SDL2, TinyCC, NASM, innoextract and Python for Windows, every
   download checked against a SHA-256. `PYTHON_TAR=<archive>` gives Python's archive yourself, and `build/builder-tools/python.stamp` makes the folder
   again when the version or the archive changes.
2. The GCC that the zip also carries is made on Windows, by the workflow (`tools/pack_gcc.sh`). Without it the package builds games with TinyCC only.
3. `tools/package_release.sh` makes `build/release/darksun-recompiled-windows-x64.zip`. It fetches the Obsidian Edition with `tools/fetch_mod.sh` at the
   commit that `packaging/obsidian-edition.txt` names (`MOD_REPO=<local clone>` takes it from there).

The zip's `builder/` makes each game's module (`build/<tag>/game.dll`) from the player's copy the first time the program starts that game
(`tools/build_game.py`; [DESIGN.md](DESIGN.md), "Built on the player's machine").

### Linux

The Linux downloads are the same folder as a tarball and an AppImage. On Ubuntu 22.04,
`tools/setup_builder_tools_linux.sh` once fetches Python 3 (python-build-standalone, trimmed) and innoextract,
builds TinyCC and SDL2 from source (install `libsdl2-dev` first, for the headers), copies the system's NASM (install `nasm` first) and fetches the pinned appimagetool and type 2 runtime;
`tools/pack_gcc_linux.sh build/builder-tools/linux/gcc` (the workflow's `gcc-pack-linux` job, or
run on Ubuntu 22.04) cuts down Ubuntu's GCC; then `tools/package_linux.sh` makes
`build/release/darksun-recompiled-linux-x64.tar.gz` and `darksun-recompiled-linux-x64.AppImage`, with the Obsidian Edition in them as in the Windows zip.
`tools/linux_release_startup.sh` and `tools/linux_release_build.sh` are the smoke checks the
workflow runs in minimal Ubuntu and Fedora containers.

### Windows, with the games built in

This is a private test build, cross-built from Linux: `tools/setup_mingw_sdl.sh` once, then
`tools/package_windows.sh` makes `build/darksun-recompiled-windows-x64.zip`
with `dsun.exe` and `SDL2.dll`. The translated code is the same; only the
runtime is compiled for Windows.

## A scripted run

`--headless --seconds 20 --shots build/shots` runs the program without a window and
saves the screen once a second; `--input "3:key=ESC 5:click=160,100"`
scripts keys and clicks, and `73:wait=picks/0` stops the script's clock until the creation board's
spells window is ready (`parse_input` in `runtime/host.c` has every step). Addresses the game reached that no translated
function covered are written to `build/ds1/misses.txt`; `tools/rebuild.sh`
feeds them back in.
