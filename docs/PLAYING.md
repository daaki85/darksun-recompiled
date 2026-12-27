# Playing Dark Sun Recompiled

A how-to for players. It covers what you need, how to install and start the
program, how it behaves while you play, the Obsidian Edition mod, and what
to do when something goes wrong. How the program works inside is in
[DESIGN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md); where the project stands is in
[STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md).

**Read this first.** The project is an alpha. The opening areas of each game have been played through on it, and only
parts of the rest ([STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)
lists them), so it may stop with an error. Keep your DOSBox installation: a game's saves
load in both, but each engine may read a different copy of them (see [Switching engines or the
mod](#switching-engines-or-the-mod)).

## Quick start

### On Windows

Five steps. The pictures show Windows 11; on Windows 10 the same windows look a little different.

**1. Install the games.** Install *Dark Sun: Shattered Lands* and/or *Wake of the Ravager* from GOG,
as you would to play them in DOSBox. To play with the Obsidian Edition, install **both**.

**2. Download the program.** Get `darksun-recompiled-windows-x64.zip` from the
[latest release](https://github.com/daaki85/darksun-recompiled/releases/latest).

**3. Unzip it.** Right-click the zip and choose **Extract All...**.

![Windows Explorer's Downloads folder with darksun-recompiled-windows-x64.zip right-clicked: the menu's Extract All... item](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/1-extract-all.png)

Type `C:\Games` as the folder and click **Extract**. Any folder you can write to will do, but not
`C:\Program Files`: the program keeps the games it builds beside itself.

![The Extract Compressed (Zipped) Folders window with C:\Games typed as the folder, and its Extract button](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/2-extract-to.png)

**4. Start it.** Open `C:\Games\darksun-recompiled` and double-click `dsun` (`dsun.exe`).

![Explorer in C:\Games\darksun-recompiled: the builder folder, dsun (the program), the licences, PLAYING.md, README.md and SDL2.dll](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/3-dsun.png)

*(The picture is of an earlier release. From 0.3.0 the folder also has `obsidian-edition`, the mod, and
`recomplauncher.json`.)*

The first time, Windows may say **Windows protected your PC**, because the program is not signed by a
known publisher. That is not a virus warning. Click **More info**, then
**Run anyway**.

![SmartScreen's blue "Windows protected your PC" window, with its More info link](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/4-protected.png)

![The same window after More info: the app dsun.exe, Unknown publisher, and the Run anyway and Don't run buttons](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/5-run-anyway.png)

(If an antivirus program names a *threat*, that is something else: don't override it, and report it
in the [issue tracker](https://github.com/daaki85/darksun-recompiled/issues) with the release's
version, the antivirus program and the alert's exact name.)

**5. Choose a game.** Click a game in the window that opens: under **Without the mod** to play it as
GOG ships it, under **Obsidian Edition** to play it with the mod (see
[With the Obsidian Edition mod](#with-the-obsidian-edition-mod)).

![The picker with both games found, none built yet: 1 Build Shattered Lands and 2 Build Wake of the Ravager, marked OBSIDIAN EDITION, "The whole mod: kits, outfits, shadows, dust"; 3 and 4 the games without the mod; 5 Obsidian Loader and 6 SSI transfer under Transfer a party](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/13-mod-picker.png)

The first time you start each game, the program builds it from your copy of the game. Click
**Build it**, and wait: a few minutes, once. Then the game starts by itself; next time it starts at once.
With the mod, its Loader's window opens first and makes the game's files ready, which can take a minute.

*The question for a game without the mod. With the mod it says OBSIDIAN EDITION too ([its
picture](#the-first-start-building-the-game)).*

![The build question for Shattered Lands without the mod, with Not now, Build both and Build it](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/7-build-it.png)

![The build window: its meter, the step it is on and the time so far](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/8-building.png)

**A game says *Not found yet*?** The program looks for the games where GOG installs them. If yours is
somewhere else, click the game's button and choose its folder (the one with `DSUN.EXE` in it). The
program remembers it. Then click the game again. A game marked OBSIDIAN EDITION needs [both
games](#the-obsidian-edition-needs-both-games), so it also says when the other one is missing.

![The picker with only Shattered Lands found: with the mod it Needs Wake of the Ravager too, which isn't found yet, and Wake of the Ravager's two buttons say Not found yet: click to show where Wake of the Ravager is](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/9-not-found.png)

![The Browse For Folder window that opens: Where is Dark Sun installed? Pick the game folder with DSUN.EXE in it](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/10-folder-window.png)

### With the Obsidian Edition mod

From 0.3.0 the mod comes with the program: follow the steps above and, at step 5, click a game marked
**OBSIDIAN EDITION**. There is nothing else to install.

Obsidian Edition 3.0.0 needs Dark Sun Recompiled 0.3.0 or newer: with 0.2.7 or older, Shattered Lands stops as a save
loads and Wake of the Ravager's build never ends. Update the program and the mod together. Unzip the new program into a
folder of its own, not over the old one: `C:\Games\Recompiled-0.3.1`, say, with your old mod folder still in `C:\Games`.
When you click a game marked **OBSIDIAN EDITION**, it [asks which to play](#the-obsidian-edition-that-comes-with-it).
**New version** copies your options, Journal, named saves and own maps first.

![The question Bring your things into 3.0.0: this program came with Obsidian Edition 3.0.0, and you also have 2.21.7. Its buttons are Back, Old version and New version, which is lit](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/15-old-version.png)

If it doesn't ask, it didn't find the old folder: follow the mod's [upgrade
checklist](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#updating)
before you delete that folder.

To play a copy of the mod you install yourself (0.2.7 and earlier need one):

1. Install the mod as its own README says: extract its zip the same way (for example into
   `C:\Games`). It needs Python; its *Start Obsidian Edition.bat* offers to install it.
2. Do step 3 above, but extract the zip **into the mod's folder** (the one with *Start Obsidian
   Edition.bat*) instead of `C:\Games`: type that folder in Extract All's window.

   ![Extract All's window with the mod's folder typed in: C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.5](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/11-mod-extract.png)

   ![The mod's folder in Explorer with the new darksun-recompiled folder in it, among the mod's own folders (art, docs, dos, dosbox-x, dsloader)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/12-mod-folder.png)

3. Open that `darksun-recompiled` folder, double-click `dsun`, and click a game marked
   **OBSIDIAN EDITION**: the window is the one in step 5's picture.

   The mod's Loader opens. The first start builds the mod's game: click **Build it**, and wait a few
   minutes more than for the game alone. Then the game starts beside the Loader, as it does in DOSBox.

   ![The build window for Shattered Lands marked OBSIDIAN EDITION, showing progress and time remaining](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/14-mod-building.png)

The mod's *Start Obsidian Edition.bat* uses this program too once it is there
([how the Loader chooses](#the-obsidian-edition-mod)).

### On Linux

See [Installing on Linux](#installing-on-linux).

**Played in DOSBox before?** Back up your saves first, and don't save into a slot that looks empty
or old: in *Shattered Lands* DOSBox may have kept the newer copy in the game folder's `cloud_saves`,
which this program doesn't read. [Switching engines or the mod](#switching-engines-or-the-mod) says
which copy each engine reads.

## Contents

- [What it is](#what-it-is)
- [What you need](#what-you-need)
- [Installing on Windows](#installing-on-windows)
- [Installing on Linux](#installing-on-linux)
- [The first start: building the game](#the-first-start-building-the-game)
- [Starting a game](#starting-a-game)
- [Wake of the Ravager's CD](#wake-of-the-ravagers-cd)
- [While you play](#while-you-play)
- [Saving and loading](#saving-and-loading)
- [Sound](#sound)
- [Taking a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager)
- [The Obsidian Edition mod](#the-obsidian-edition-mod)
- [When something goes wrong](#when-something-goes-wrong)
- [What is not there yet](#what-is-not-there-yet)

A translation of the games: [TRANSLATING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).

## What it is

*Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager*
(1994) are DOS games. GOG ships them with DOSBox, which runs a whole PC in
software and runs the game's code on it instruction by instruction.

Dark Sun Recompiled translates the game's own code into a native program
and emulates only the small world around it (DOS, the BIOS, the VGA, the
timer, the mouse, the sound card): the game plays its own rules, with its
own dice. One program, `dsun`, runs both games and carries none of either:
it builds each game from your GOG installation's `DSUN.EXE` the first time
([The first start](#the-first-start-building-the-game)), and reads the
game's data files from your GOG installation as it plays.

## What you need

- **The games from GOG**: *Dark Sun: Shattered Lands* and/or *Dark Sun:
  Wake of the Ravager*, installed. With the Obsidian Edition you need both, whichever one you play
  ([below](#the-obsidian-edition-needs-both-games)). The program contains none of the games' code or data. If you unpacked
  GOG's installer with `innoextract` instead, first copy what is in the game folder's `__support/save` into
  the game folder itself: without those starting files [the game quits as it
  starts](#when-something-goes-wrong). Each game is recognised by the size of
  its `DSUN.EXE` (611,408 bytes for Shattered Lands, 634,416 for Wake of the
  Ravager, GOG's versions).
- **Windows 10 or 11, 64-bit**, or an x86-64 Linux (what Linux needs is
  [below](#installing-on-linux)). There is no macOS
  build.
- A mouse, or [a game controller](#with-a-controller) (from 0.3.0). The games are played with the mouse and a few keys.
- About 150 MB free beside the program for both games and the party transfer (nearly 60 MB
  for each game), and as much again or more for the mod's two.

For *Wake of the Ravager* the program unpacks the CD's files from GOG's
`game.gog` by itself the first time, see
[Wake of the Ravager's CD](#wake-of-the-ravagers-cd).

## Installing on Windows

The [Quick start](#on-windows) has the steps, with pictures. The zip holds one folder,
`darksun-recompiled`:

- `dsun.exe`, the program, and `SDL2.dll`, which it needs beside it;
- `builder`, which makes each game from your copy of it the first time (see
  [The first start](#the-first-start-building-the-game));
- `obsidian-edition`, [the mod](#the-obsidian-edition-that-comes-with-it) (from 0.3.0);
- `recomplauncher.json`, which tells RecompLauncher how to start the games (from 0.3.0);
- this guide, the README and the licences of the libraries used.

The games it builds go into a `build` folder beside `dsun.exe`, so unzip it somewhere you can write to
(not `C:\Program Files`). The game folders it finds, or you show it, are remembered in `dsun.ini`
beside the program.

## Installing on Linux

**0.2.7 and earlier** have one Linux download (x86-64), `darksun-recompiled-linux-x64.tar.gz`, and
need SDL2, Python 3 and GCC installed first. These commands add what the Obsidian Edition needs too:

- Ubuntu 22.04 or newer: `sudo apt install libsdl2-2.0-0 python3 build-essential nasm python3-tk`.
- Fedora: `sudo dnf install 'libSDL2-2.0.so.0()(64bit)' python3 gcc glibc-devel nasm python3-tkinter`.

On a Steam Deck, or without administrator access, follow the `PLAYING.md` inside that download.

**From 0.3.0** there are two Linux downloads: that `.tar.gz` and
`darksun-recompiled-linux-x64.AppImage`, the same folder packed both ways. Both carry everything the
program and the builder need: SDL2 and the C++ and GCC runtime libraries beside `dsun`, and the
builder's own Python 3, NASM and GCC (with TinyCC as the fallback). Playing either game, with the
[Obsidian Edition that comes with it](#the-obsidian-edition-that-comes-with-it) or without, needs
none of them installed beforehand, nor administrator access, nor the network. Or build it from
source: [BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md).

Extract the whole archive into a writable folder and start the picker from the terminal:

```sh
cd ~
tar -xzf ~/Downloads/darksun-recompiled-linux-x64.tar.gz
cd darksun-recompiled
./dsun
```

From 0.3.0, RecompLauncher installs the AppImage itself: it unpacks the AppImage into its library and runs its
`AppRun`. Its Easy Setup asks for each game's folder (the one with `DSUN.EXE`) and runs
`dsun --prepare` to build that game's module without a window (an Obsidian Edition tile asks for both games' folders); the tile then starts straight into
the game, and its settings, build, log and saves stay in RecompLauncher's data folder for it (below).
Each game has two tiles: one with the [Obsidian Edition](#the-obsidian-edition-that-comes-with-it),
which opens the mod's Loader, and one as the game ships.
To start the AppImage by hand, unpack it first, because the program writes the game's build beside
itself and an AppImage mounted by FUSE is read-only:

```sh
chmod +x ~/Downloads/darksun-recompiled-linux-x64.AppImage
~/Downloads/darksun-recompiled-linux-x64.AppImage --appimage-extract
./squashfs-root/AppRun
```

The first build writes `build/<game>/game.so` beside the launcher. Neither download needs FUSE nor
changes to the Steam Deck's read-only system partition.

Install your own supported games first. If the picker says one isn't found, in another Steam library or a Heroic
folder of your own, click it, choose its folder (the one with `DSUN.EXE`), then click the game again. The folder window
is zenity's or kdialog's. With neither installed the click does nothing: write the folders into a file named `dsun.ini`
beside `dsun` instead, one line for each game and no quotes, and start the program again:

```
ds1=/path/to/Shattered Lands
ds2=/path/to/Wake of the Ravager
```

To start a game without the picker (for an unpacked AppImage, `./squashfs-root/AppRun` in place of `./dsun`):

- with the mod: `./dsun --obsidian --game="/path/to/Shattered Lands"`
- without it: `./dsun --game="/path/to/Shattered Lands"`

For the Obsidian Edition (0.3.0 and later; with 0.2.7, extract inside the mod's folder first), select an Obsidian
button: the picker starts the mod's Loader (`dsloader launch`) with the bundled Python, the selected game and the
absolute path to this launcher. To use another copy of the mod, extract the release beside or inside its
`obsidian-edition` directory. Set `PYTHON` to choose another interpreter (`python3 -m tkinter` checks that it can open a
window). The separate `--mod` option starts the mod's already-prepared files directly; use the picker for the Loader
window.

## The first start: building the game

The program you download is this project's own code and nothing of the
games. Each game's code is made on your computer, from your own copy, the
first time you start that game:

1. A box says the game will be built from your copy. Click **Build it**
   (**Not now** stops, and nothing is made). When the other game is
   installed and not built yet, **Build both** builds this game and the other one, one
   after the other, then shows the picker to choose what to play; with
   the Obsidian Edition its Loader prepares the other game's files,
   builds it, and its window is there with its Play buttons. The
   button under the mouse brightens; the gold outline and arrow mark the
   one Return presses (Left and Right move it).
2. A window shows the builder's steps: it reads the game's `DSUN.EXE`,
   finds its routines, translates them to C, translates the sound drivers,
   and compiles the result with GCC (bundled on Windows, and on Linux from 0.3.0).
   If GCC fails and TinyCC is available, the builder tries TinyCC. It builds in seconds,
   and the resulting game runs at about a third of GCC's speed. On a slow PC it can be slower than DOSBox.
   The window's meter and the lines under it move every second while it works: how far it is in all,
   the step, the files compiled, the time so far and, once it can tell, a rough time left. With the
   Obsidian Edition its Loader's status line says it too, in place of "Not connected", until the game
   starts. A build that seems slow is still working while the meter moves; a rebuild on the same PC
   guesses the time left from that PC's last build. Escape hides it: the build
   goes on, and the game (or the build's message) comes up when it is done.
3. The game starts. Next time it starts at once.

![The build question for Shattered Lands with the Obsidian Edition: Not now, Build both and Build it on stone buttons, Build it marked with the gold outline and arrow as the one Return presses](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/build-question-hover.png)

![The picker with both games found and all built but Wake of the Ravager with the mod (row 2 says Build), under three headings: Obsidian Edition (rows 1 and 2, the two games with the mod, marked OBSIDIAN EDITION), Without the mod (rows 3 and 4, the two games as they ship) and Transfer a party (row 5, Obsidian Loader, and row 6, SSI transfer). The mouse is over row 1, lit, and row 3 has the gold outline and arrow as Return's choice](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/picker-hover.png)

The picker says what each button does: **Launch** before a game that is
built and starts at once, **Build** before one that is made first. A built
game has a small **Rebuild** button at its right (or press R with it lit):
it starts the game, which asks first whether to build it again. **Just launch**
in that question plays it as it is.

How long a first build takes depends on the computer and the game: expect a few minutes for
a game, longer for a game with the mod, under a minute for the party transfer. The progress line
says how far it has got. Each build needs room for the game it makes (nearly 60 MB, more for the
mod's) beside the program. Measured times, dated, are kept in
[research/FIRST-BUILD-TIMES.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/research/FIRST-BUILD-TIMES.md).

What it makes goes into `build/<game>` beside the program (`ds1`, `ds2`, `ct`
for the party transfer, and `ds1o` and `ds2o` for the Obsidian Edition), or under the `--data`
folder when one is given (as RecompLauncher starts it):
the memory image, the translated code, and the game's code compiled, `game.dll` on Windows and
`game.so` on Linux. Nothing is downloaded and nothing is sent anywhere. After the mod is
updated to a release with a new helper, the next start of each of its games asks to build it
again. So does the first start after an update of this program that needs newer game code than
the one that made the game (0.3.0 does, for every game made by 0.2.7 or earlier), and a game
without the mod whose `DSUN.EXE` has changed. A build that fails or is stopped leaves the game
made before as it was, and the message says why it stopped. To build a game again by hand, delete its folder, use the picker's
**Rebuild**, or start `dsun --rebuild` once (for a game without the mod). Each way asks before it builds. Each folder's `build.log` says what its
build did: it is the first file to look at when a build stops.

## Starting a game

### The picker

Started with no option, the program opens the picker. Choose your game: under **Obsidian Edition**
to play *Shattered Lands* or *Wake of the Ravager* with the mod (each button marked OBSIDIAN
EDITION), or under **Without the mod** to play it as GOG ships it. Click a button, or press its
number and then Return; a gold outline and arrow mark the button Return starts. Click **Exit** or press Escape
to close the picker.

The picker, build question, messages and Building window have no title bar. On Windows the
desktop shows through around the stone and the picker's fire; elsewhere they are plain rectangles
with black around the stone. Drag anywhere on the artwork
except a button to move the window. Escape hides the Building window while the build continues.

When both games are found, a third heading, **Transfer a party**, follows. With the mod it has
**Obsidian Loader** (the mod Loader's transfer, for a party played with the mod) and **SSI
transfer** (SSI's own utility, for a party from the original game); without the mod, **SSI
transfer** alone (see [Taking a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager)).

When a newer version of the program is out, a line at the foot says so. **Open its page** (or N) opens the download page in
your browser; the program downloads and changes nothing itself. It asks GitHub for the newest version's number each time the
picker opens, and sends nothing about you. With no internet there is no line, and no start waits for one. **Stop telling
me** ends the question and the line, here and in the mod's Loader when you open it from here. To have them back, delete the
line `newversion=0` from `dsun.ini`. RecompLauncher brings new versions itself, so a start from it, or with `--data`, asks
nothing.

A button that can't start yet stays in the list and says why:
- *Not found yet*: click it and show the program the game's GOG folder (the one with
  DSUN.EXE). The folder is remembered, and the picker comes back with the game found: click it again.
- *The mod's folder not found*: an OBSIDIAN EDITION button when the program finds no copy of the mod. From
  0.3.0 the mod comes with it, so its `obsidian-edition` folder is missing: unzip the release again, whole. To use
  a copy of your own, put its `darksun-recompiled` folder in the one with *Start Obsidian Edition.bat*, or write the
  mod's folder into `dsun.ini` as `mod=C:\path\to\that\folder`. (From 0.3.0 the
  picker also finds the mod's download unzipped beside the program or inside its folder, under the zip's own
  name; the newest version is used.)
- *Needs Wake of the Ravager too, which isn't found yet* (or *Shattered Lands*): the mod needs both games. Click
  the button and choose the missing game's folder.

  ![The picker with no mod beside the program: 3 Build Shattered Lands and 4 Build Wake of the Ravager, the games as GOG ships them, not built yet; 1 and 2, the games with the Obsidian Edition, say the mod's folder was not found; 5, SSI's party transfer](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/6-picker.png)

The OBSIDIAN EDITION buttons hand the start to the mod's Loader, which prepares the mod's files and
starts the game on this program with the options saved in its Options tab (kits, the mod's rules,
outfits and shadows on the map, dust, scrolling with the middle button and the dice log, unless you
switched some off); the Loader's window opens beside the game, as it does in DOSBox. The game
window's title then ends in *(Obsidian Edition)*. The first start of each game with the mod builds
the mod's game first, and so does the first after a mod update that changes its helper (or a Loader
choice that changes the patched game, [below](#the-obsidian-edition-mod)).

#### The Obsidian Edition needs both games

From 0.3.0 the Obsidian Edition starts only with both games on the computer, whichever one you play, because it
takes pictures from the files of both. GOG and Steam sell the two together, so you probably own both already:
install the missing one. If it is installed somewhere the program doesn't look, click the game's OBSIDIAN EDITION
button, answer **Yes** and choose the missing game's folder. It is remembered. For the game you aren't playing any
copy will do: GOG's, Steam's or the original disc's.

Answering **No** starts nothing and changes nothing, your saves included. The games **Without the mod** still
need only the one you play.

### Where it looks for the games

Before the picker opens, the program looks for each game in this order: `game/ds1`
or `game/ds2` beside itself and beside the folder it was started from; the folder remembered in
`dsun.ini` beside the program; GOG's usual install folders
(on Windows `GOG Games`, `GOG Galaxy\Games`, also under `Program Files`, and `Games` on drives C
to H; on Linux `~/GOG Games`, `~/.wine/drive_c/GOG Games`, `~/Games`, `~/.local/share/games`, and
the games under `~/Games/Heroic` and `~/.local/share/Steam/steamapps/common`), in a folder with
GOG's name for the game or GOG Galaxy's (`Dark Sun`, `Dark Sun 2`). A game not found there is
marked *Not found yet* on the picker and asked for with a folder picker (on Linux, zenity's or
kdialog's; with neither installed the click does nothing, so [write the folder into
`dsun.ini`](#installing-on-linux)) when its button is clicked; the folder you choose is
remembered. The picker lights the button chosen last time (`pick=` in `dsun.ini`).

### Starting without the picker

These skip the picker:

- `dsun --game <folder>` (or `dsun --game=<folder>`) starts the game in that folder, without the mod.
- `--game-ds1=<folder>` and `--game-ds2=<folder>` (what RecompLauncher's tiles use) do the same, and
  the folder must be that game's: *Shattered Lands* for `ds1`, *Wake of the Ravager* for `ds2`. With
  the two swapped the program says which game the folder holds, and starts nothing.
- `dsun --prepare --game=<folder>` (RecompLauncher's setup step) builds the game's module without
  a window, printing `progress 0.NN <text>` lines, and says `progress 1 Already built` when the
  module is current.
- `--data <folder>` (or `RECOMPLAUNCHER_DATA`, which RecompLauncher sets) keeps everything the
  program writes under that folder: `dsun.ini`, `build/`, `cache/` (the unpacked CD), `dsun.log`
  and the saves (`saves/shatteredlands` and `saves/wakeofravager`). Without it they are beside the
  program and in the game folder, as below.
- `dsun --transfer` starts SSI's party transfer utility directly, the picker's **SSI transfer**
  ([Taking a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager)). It knows only
  the original game's items: with the Obsidian Edition use the picker's **Obsidian Loader**
  instead, which asks which save to take the party from (check the save's date before you choose).
- `dsun --obsidian --game=<folder>` (RecompLauncher's Obsidian Edition tiles) starts that game with the
  [Obsidian Edition that comes with the program](#the-obsidian-edition-that-comes-with-it), through
  its Loader, and ends when the Loader's window closes.
- `dsun --mod <folder>` starts the mod's prepared files without its Loader
  ([The Obsidian Edition mod](#the-obsidian-edition-mod)).
- The environment variable `DS_GAME=ds1` or `ds2` starts that game of those found.
- With no window to show (`--headless`, or on Linux no display), the program starts the first
  game it found, or says *No game found*.

On Windows, other ways to name a game:
- Open a command prompt in the unzipped folder and run
  `dsun.exe --game "C:\GOG Games\Dark Sun Shattered Lands"`. Add `--build-only`
  to build a game without starting it.
- Make a shortcut to `dsun.exe` and add
  ` --game "C:\GOG Games\Dark Sun Shattered Lands"` to its target, after
  the closing quote of the program's path.
- Copy (or link) your game folder to `game\ds1` (Shattered Lands) or
  `game\ds2` (Wake of the Ravager) beside `dsun.exe`.
- Edit `dsun.ini`: one line per game, `ds1=C:\where\it\is` and
  `ds2=...`. Delete the line to be asked again.

Each game needs what the builder made for it, `build/ds1` or `build/ds2`
(its memory image and its compiled code), beside the program or, with
`--data`, in the data folder; the program builds it when it is missing.

The program writes a log of what it does. On Windows it is `dsun.log`
beside `dsun.exe`, written on every start (the start before is kept as
`dsun-previous.log`), or `%TEMP%\dsun.log` when the program's folder can't be written. With
`--data` or `RECOMPLAUNCHER_DATA` it is `dsun.log` in the data folder on both systems, the start
before kept as `dsun-previous.log`. On Linux without a data folder it is the standard error; to
keep it, redirect it:

```
./dsun --game ~/"GOG Games/Dark Sun Shattered Lands" 2> log.txt
```

`log=full` in `dsun.ini` (or the environment variable `DS_LOG=full`) keeps
every line: otherwise each place in the program writes at most 300.

## Wake of the Ravager's CD

*Wake of the Ravager* reads its data from a CD. GOG ships the CD as
`game.gog` in the game folder, a raw disc image, and the music as
`MUSIC\TrackNN.ogg`. The program plays the music from the OGG files as the
game asks for its CD audio tracks, and unpacks the data files from
`game.gog` by itself the first time it starts the game, into a folder
called `cd` inside the game folder (264 files, 90 MB, a few seconds). That
folder is the game's drive D: from then on. With `--data` or `RECOMPLAUNCHER_DATA` it is unpacked
into `cache/ds2` under the data folder instead, so the game folder stays untouched; a `cd` folder
the game folder has already is read where it is. Nothing to install for it; the folder it unpacks into must be writable for that first start. The log says
`unpacking the CD's files from ... (once)` when it does it, and `no .../cd
and no game.gog: the CD's files are missing` when it finds neither. If
the unpacking fails, the game does not start without its CD: a window,
**The CD couldn't be unpacked**, says whether `game.gog` is damaged or the
folder could not be written, and the next start unpacks again. (With no `game.gog` at all it does start, with no
music and without the CD's speech and scenes.)

## While you play

- **The window** can be resized. Both games show a 16:9 map with the centred interface.
  With the mod, the combat log opens at bottom right.
  **The mouse wheel zooms the map** while you walk or fight: forward to zoom in, back to zoom
  out, in five steps (2x, 2.5x, 3x, 4x and 5x the game's pixels on a 1080-line screen; 3x at
  first, 5x the original view's size). The interface and the combat log keep their size; the
  wheel does nothing while a window is open over the map, and over the combat log it only
  scrolls the log. The zoom is remembered in `dsun.ini`
  (`zoom=3`); `DS_WIDE_ZOOM=2` to `5` starts at that zoom instead.
  The map scrolls with the pointer at the window's edges, or dragged with the wheel held down, and
  glides evenly between the game's four-pixel scroll steps (`DS_WIDE_GLIDE=0` moves it a whole
  step at once).
  A left click on the extra map outside the original view walks the party there, up
  to 80 squares, round what is in the way (a closed area stops it as in the game; until 0.3.0 the party
  went to the edge of that view first, and a wall there gave NO PATH FROM HERE). With the Obsidian
  Edition, **Alt** rings and names what can be used all over the picture, and a click on a far name goes to
  its thing. The look pointer reaches 20 squares, and not through walls, as in the original; it has its red
  ring over whatever it can't reach. A right click there changes the pointer's mode, as
  on the original view. From 0.3.0: in a fight, or with a spell, a shot or the look pointer, the map scrolls
  until the spot is in the game's view, and then the click lands there. Inventory, shops and
  conversations have wide layouts of their own, and with the Obsidian Edition so does character
  creation, whose board has SPELLS, PSIONICS and WEAPONS buttons that open the game's own pick
  windows before DONE; every other window (menus, save and load, USE,
  the overhead map, rest, level-up) shows at the interface's size over the darkened map, and the
  title, main menu, character creation without the mod and cut scenes at the same size on their
  own background.
  Set `DS_WIDE=0` to use the original 4:3 display throughout. **F11** or **Alt+Enter** switches to full
  screen and back. Drag the game's stone title bar to move the window; without the Obsidian Edition, holding
  **Alt** and dragging the picture moves it too (with it, Alt shows what can be used). Drag its outer edges or corners to resize it. The bar and border disappear in
  full screen. A window too big for the screen is made smaller to fit it, in the same shape.
  The two buttons minimise and close the game. Closing it or pressing **Alt+F4**
  ends the game at once without saving your progress.
  The size and full screen are remembered for the next start in `dsun.ini`
  beside the program (`window=960x540`, `fullscreen=0`, `zoom=3`); another line,
  `scale=linear`, smooths the picture instead of the sharp pixels
  (`scale=nearest`, the default). Started from the Obsidian Edition's Loader, the size and full
  screen are the Loader's **Game window** choice instead (16:9 sizes with the wide view), which it
  passes as `DS_WINDOW=WxH` and `DS_FULLSCREEN=0|1`.
- **The frames a second**: **F12** shows them in the picture's upper left corner and hides them again. So does the left stick
  pressed with RT held, on a [controller](#with-a-controller). They are off at first and remembered in `dsun.ini` as
  `fps=1`, and `DS_FPS=0|1` goes before it; the Loader's **Show FPS** counts until you press F12, and
  again once you click its box. There are two numbers. **FPS** is how many pictures the window
  shows a second, up to your screen's own rate. **Game** is how many new ones the game finished in that second: up to about 70 while
  the party walks, and few when little moves. A low FPS means that your computer can't keep up, or that it saves power.
- **The mouse** is the game's: the pointer is the game's own pointer, drawn by the game. In the
  wide view the program draws it at the mouse, over everything, combat log included. Over the title
  bar, the window's edges and the black bars of a window that isn't 16:9, the desktop's pointer
  shows instead. Nothing in the game stays lit under it. In a shop's wide
  shelf the good under the mouse is named in the name strip, as in the game's own shop (from 0.3.0). The right
  button opens the games' pop-up menus (on the character roster, a right click on a slot gives NEW /
  ADD / CANCEL).
- **The mod's own pages** (both games, started through the Obsidian Edition's Loader): the Journal, the world map to
  travel by, the Keys page and the Merchants' Calendar. They open from the game menu (Escape), and outside a fight the
  calendar also opens with a click on the date in the combat log. The game pauses while a page is up, and Done or Escape resumes play.
  [Playing with the mod](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md)
  tells how each works. The Journal, the world map, the Keys page and that menu need Obsidian Edition 3.0.0; the
  calendar needs 2.21.6 or later.
- **The keys** are the games' own: Escape for the menus (with the Obsidian Edition, the game menu), the games' letter
  shortcuts (such as E for Effects) and so on, as in the manuals. **A** (or **F6**) stops and starts the games'
  animations. With the Obsidian Edition that includes the [movements of people and creatures who stand
  still](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#figures-that-move-while-they-stand).
  On a controller, A is a click instead. Holding
  **Shift** during the intro of *Wake of the Ravager* skips it, as the game
  itself allows.
- **Speed**: the game runs at the pace of the original's timers (its 18.2 Hz
  clock and the music's 120 Hz timer), not as fast as the computer can.

### With a controller

From 0.3.0 both games, with the Obsidian Edition or without, can be played with a game controller: Xbox, PlayStation
and most others, and the built-in one of a handheld such as the ROG Ally or the Steam Deck. Plug it in before or while you play; there
is nothing to switch on. The mouse and the keys go on working beside it. The names below are an Xbox controller's.
From the versions after 0.3.0 and Obsidian Edition 3.0.0, the buttons are listed in the game too while a controller is
connected: press Start, then choose **Keys**. The D-pad or the right stick turns its pages, and B closes it.

| Control | On the map | In a fight | In a window |
|---|---|---|---|
| Left stick | moves the pointer | the same | the same |
| A | left click: walk there, talk, press a button | left click | left click |
| X | right click: the next pointer | the same | right click |
| B | Escape | Escape | closes it |
| Y | inventory | attack the enemy picked (with the mod) | |
| D-pad | walks, a step at a time or held | moves the pointer a little | the same |
| LB, RB | the leader before, after | the enemy before, after | |
| LT held | shows what can be used (with the mod); A on a name acts on that thing | the same | |
| Right stick | scrolls the map | the same | turns a page's list |
| Left stick, right stick pressed | zoom out, in | the same | |
| Start | the game menu | the same | |
| Back | the area map | the same | |

With **RT held** the buttons do the less frequent things:

| Control | On the map or in a window | In a fight |
|---|---|---|
| A, B | answer Y (yes), N (no) | the same |
| X | take all, while looting | guard |
| Y | sell plain gear, in a shop | wait |
| LB | quick save (without the mod, the save window) | take the move back |
| RB | the load window | the end of move menu |
| D-pad up, right, left, down | cast a spell, USE, character, the combat log (without the mod, effects) | the same |
| Left stick pressed | the frames a second, on or off (after 0.3.0) | the same |
| Start, Back | Enter, Space | the same (Space takes the party off computer control) |

In the program's own windows (the picker, the question before the first build) the D-pad moves between the buttons, A
presses the lit one, and B goes back. Names still need a keyboard: when you make a character, the game's own
name can stay.

On [the mod's own pages](#while-you-play) (the Journal, the world map, the calendar, Keys) the D-pad does what the arrow
keys do, and the right stick turns the page's list. A clicks if you moved the stick last, and is Enter otherwise.
Start is Enter too, and B closes the page. The other buttons do nothing there.

- **ROG Ally**: set **Control Mode** to **Gamepad** in the Command Center. In its Desktop mode the Ally turns its
  buttons into a mouse and keys of its own, and in Auto it may choose that mode for a game it doesn't know. To tell which
  mode it is in, see which stick moves the pointer: the left one in Gamepad, the right one in Desktop. The game also shows
  a short tip at the top of the picture when it notices Desktop mode.
- **Through Steam**: choose the **Gamepad** template in Steam's controller settings for the game, or both Steam and the
  program would move the pointer.
- **Settings**, lines of `dsun.ini` beside the program: `controller=0` switches it off, `controllerspeed=50` to `200` is
  the pointer's speed (`100` at first), and `controllerswap=1` swaps A and B. `DS_CONTROLLER=0|1` goes before the
  first of them.

## Saving and loading

**To save and play on**, press **F1** on the map, in either game: the save window opens. Pick a slot and name
the save. **F2** opens the load window. Neither game saves in a fight. With the Obsidian Edition, **F5** saves at
once. **F9** opens the load window with the newest quick save or autosave chosen ([its saves](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md#saving-and-loading)).

**To save and leave *Shattered Lands***, press **F3** for the exit menu ("Exit: save game?"; without the Obsidian
Edition, Escape opens it too), choose SAVE,
then pick a slot and name the save. **Saving from that menu closes the game**: it exits to DOS, which here
closes the program. To go on, start the game again and choose LOAD SAVED GAME on the title menu.

The games save where they always did: `SAVE01.SAV` to `SAVE10.SAV` in the game folder, with
`CHARSAVE.GFF` (the roster of characters). The files are in the same format as DOSBox's, so a game
saved here loads in DOSBox and the other way round; but each engine may read its own copy, so read
[Switching engines or the mod](#switching-engines-or-the-mod) before you change how you play.

With `--data <folder>` or `RECOMPLAUNCHER_DATA` (how RecompLauncher starts the program), saves and
rosters are kept in `<data>/saves/shatteredlands` or `<data>/saves/wakeofravager` instead, and the
game's folder is left untouched: a save already in the game folder is still read when the saves
folder has none, and what the game writes goes to the saves folder. The game
folder's own copy is never deleted or renamed (the games' save windows have no button for either). If
one ever is through the program, a small file such as `SAVE01.SAV.deleted` in the saves folder keeps
that copy out of the game's list; delete that file to see it again. If nothing can be written in the saves folder, the program says so and doesn't start
the game. The files mapped are
`SAVE01.SAV` to `SAVE10.SAV` (and the mod's `SAVB`, `SAVC`, `SAVD` and `SAVQ` pages),
`CHARSAVE.GFF`, `DARKSAVE.GFF` and `DARKRUN.GFF`. The Obsidian Edition's saves are in
[folders of their own](#the-obsidian-edition-that-comes-with-it).

A save is written beside the old one and takes its place once it is whole, so a full disk, a crash or a power cut while the game
saves leaves the one before as it was. If another program, such as a cloud drive, put a save of its own in that slot
meanwhile, that one is kept beside it as `SAVE01.SAV.other`. If the save can't be written, a message says so, also when you are just closing the game: free some room, unlock a
read-only file or close the program that holds it, then **Try again**; **Give up** goes on without that save. A file ending in `.new` is one that a stop cut off: you can delete it.

After a save that failed, the original games can write one that can't be loaded and still say it worked. The program checks each save before it takes the
older one's place. If a message says that one came out damaged, choose **Keep older**, then save once more. If it comes again, close the game,
start it again and load your last save.

Back your saves up now and then all the same: the program is an alpha.

### Switching engines or the mod

**A slot looks empty, or older than you remember?** Don't save over it: its newer copy may be in the
other folder (the first row below). The same save files load in this program and in DOSBox, but not
always the same copy of them, and the Obsidian Edition changes what the games without it can read.
Before any of these changes, back up the save and roster files of both games' folders (and
of their `cloud_saves` folders, where there is one):

| What you change | What to know |
|---|---|
| *Shattered Lands*: from DOSBox or DOSBox-X to this program, or back | DOSBox and DOSBox-X (GOG's setup and the mod's Loader) look for a slot in the game folder's `cloud_saves` first, and use the game folder's copy only when `cloud_saves` lacks it. This program reads the game folder alone. So a slot that looks empty or old may have its newer copy in the other folder: compare the two files' dates before you save over it. |
| *Wake of the Ravager*: from GOG's own shortcut to this program or the mod's Loader | GOG's setup for the sequel looks in its `cloud_saves` first too. This program and the Loader read the sequel's folder alone: copy a save you miss from `cloud_saves` into it, and keep a copy of any file it would replace. |
| *Shattered Lands*: from the Obsidian Edition to the game without it | The game without the mod reads only page 1 of the save window (`SAVE01.SAV` to `SAVE10.SAV`), and only a save holding none of the mod's items. The mod's other pages (`SAVB`, `SAVC`, `SAVD`, and QUICK's `SAVQ`) need the mod. |
| *Wake of the Ravager*: from the Obsidian Edition to the game without it, on either engine | Each start from the mod's Loader converts the sequel's roster and saves to its wider character sheets, which the game without the mod can't read. Keep starting the sequel from the Loader until you have converted them back with it ([your sequel saves are converted](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RAVAGER.md#your-sequel-saves-are-converted)), and do that before you delete the Loader. Converting back drops the weapon specialties. |

If your saves look empty or older than you left them, don't save into that slot: follow the mod's
[My saves look empty](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#troubleshooting)
(its Troubleshooting list) and [Where your saves
are](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#where-your-saves-are).

## Sound

Music plays through the game's own translated AdLib driver on an emulated
OPL3 chip, and speech and effects through an emulated Sound Blaster, as the
game would with that hardware. *Wake of the Ravager*'s music is CD audio,
played from GOG's OGG files. There are no sound settings: the game's own
`SOUND.CFG` is ignored (GOG's Shattered Lands copy selects an MT-32 whose instrument file GOG
does not ship). *Shattered Lands*' music comes from the first of these that is usable:

1. an MT-32, when the program is given its ROMs ([MT-32 music](#mt-32-music));
2. a Gravis UltraSound, when it is given the card's patches
   ([Gravis UltraSound music](#gravis-ultrasound-music));
3. otherwise the FM music, on AdLib plus Sound Blaster.

A General MIDI synthesizer or MIDI device on the computer is not used.

Everything is as loud as in GOG's DOSBox (0.74, as GOG sets it up): speech
and effects at the level the game menu's SOUND EFFECT VOLUME bar sets (both
games start it at half, where an effect plays about 21 dB under its
recording; the mod's Loader starts Wake of the Ravager with it full, its
speech as loud as its music), the FM music at DOSBox's level for the chip,
and the CD's music as it was recorded, which no bar changes there or here.

On Linux, ALSA may print a few configuration errors at start when no sound
device is configured; they are harmless.

### MT-32 music

(With the Obsidian Edition, **MT-32 ROMs** and **GUS patches** on its Loader's Options tab do what the
`dsun.ini` lines below do.)

The games were scored for the Roland MT-32, and GOG's Shattered Lands copy
even asks for one; without it the program plays the Sound Blaster Pro FM
music GOG's Wake of the Ravager is set up with. The program carries an MT-32
emulator (Munt's mt32emu) and plays through it when it has the MT-32's own
ROMs, which are Roland's and not shipped here:

1. Put `MT32_CONTROL.ROM` and `MT32_PCM.ROM` (or a CM-32L's
   `CM32L_CONTROL.ROM` and `CM32L_PCM.ROM`) in a folder of your own.
2. Add a line to `dsun.ini` beside the program: `mt32roms=C:\path\to\the\folder`.
3. Start the program: the log's `[mt32]` line says the ROMs were taken and the
   music comes from the MT-32; the game's own SOUND.CFG is still never read.

Without the line, or with the files missing, the music is the next in the
[order above](#sound): the GUS patches when they are given, else the FM music.

### Gravis UltraSound music

Shattered Lands also came with music for the Gravis UltraSound, General MIDI
played from the card's instrument patches through Gravis's UltraMID. The
program stands in for the card and UltraMID and plays that music from GUS
patch files (`.pat`) you supply; none are shipped here. Either kind works:

- **Gravis's own patches**, the `MIDI` folder of an UltraSound install
  (`ULTRASND\MIDI`, with `acpiano.pat` and the rest). The instruments are
  found by the game's own UltraMID map (`UM206A.INI`, `UM206.INI` or
  `UM200.INI` in the game's folder, the one the game's `SOUND.BAT` would pick
  for those files).
- **A patch set with a TiMidity configuration**, such as eawpats or freepats:
  name its `.cfg` file, or a folder holding `timidity.cfg`, `gravis.cfg`,
  `freepats.cfg`, `ultrasnd.cfg` or `gus.cfg`. The `dir`, `source`, `bank 0`,
  `drumset 0` lines and the instruments' `amp=` and `note=` are read.

1. Add a line to `dsun.ini` beside the program:
   `guspatches=C:\ULTRASND\MIDI` (the folder, or the `.cfg` file).
2. Start the program: the log's `[gus]` line says which patches were taken
   and the music comes from them. A patch missing from the folder is played
   with the stand-in the UltraMID map gives it (as a card with less memory
   would), or another instrument of its family.

With an MT-32's ROMs given as well, the MT-32 plays. *Wake of the Ravager*'s
music is CD audio, so the line changes nothing there. The synthesizer plays a
patch's samples, loops and volume envelope; it has no vibrato, tremolo, reverb
or chorus.

## Taking a party to Wake of the Ravager

*Wake of the Ravager* can start with the characters of a *Shattered Lands*
save. There are two ways, and which to use depends on the party:

- **A party from the Obsidian Edition** (its own items, kits and weapon specialties): the
  picker's **Obsidian Loader**, under *Transfer a party* (marked OBSIDIAN EDITION: *carries mod
  items, kits and weapon specs*; it needs Obsidian Edition 2.21.6 or later), which is the mod Loader's **Take the party to Wake of the Ravager...**. The Loader asks
  which *Shattered Lands* save. If the sequel's roster already has characters of the same names, it asks
  whether to replace them. It puts the party into that roster with the mod's own items, kits, weapon specs,
  ages and ceramic pieces (a weapon a spell made stays behind), and shows what came across. Close that window
  and the picker is back: start *Wake of the Ravager* with the Obsidian Edition and **ADD** the characters on
  its CREATE CHARACTERS screen. SSI's utility knows only the original game, and turns the mod's items into
  money bags.
- **A party from the game as GOG ships it**: SSI's utility, below (the picker's **SSI
  transfer**, which says *the original game's items only* when the mod is there).

SSI's utility, `CHARTRAN.EXE` in the *Wake of the Ravager*
folder, is built into the program too. Start it with both games installed
where the program finds them (see [Starting a game](#starting-a-game)):
when it finds both, its picker offers **SSI transfer** under *Transfer a party*. Or from a command prompt:

```
dsun.exe --transfer
dsun.exe --transfer --ds1 "C:\GOG Games\Dark Sun Shattered Lands" --ds2 "C:\GOG Games\Dark Sun Wake of the Ravager"
```

The utility is the original, a DOS text-mode program, drawn in the same
window: it shows the two game folders as `C:\DSUN` and `C:\RAVAGER` (that
is what it calls them; they are the two folders above, whatever they are
really named), **Enter** accepts them, it lists the saves it found in the
*Shattered Lands* folder with a letter each, and the letter you press
transfers that save's characters into *Wake of the Ravager*'s roster, the
`CHARSAVE.GFF` in its folder. It prints the characters' names, its note
that not every item and spell has a counterpart in the sequel (those
become money or something similar), and ends by itself. The sequel's
CREATE CHARACTER screen then offers them. The written roster is byte for
byte what the utility writes under DOSBox (the same save, the same
result), so a party transferred here is the same party.

The *Shattered Lands* folder needs the save you want to transfer in it
(`SAVEnn.SAV`); the utility reads it as it is, and a game saved by this
program or by DOSBox is the same file. With `--data` or `RECOMPLAUNCHER_DATA` it also lists the saves in
`<data>/saves/shatteredlands`, and the roster it writes goes to `<data>/saves/wakeofravager`, where the
sequel started that way reads it.

## The Obsidian Edition mod

### The Obsidian Edition that comes with it

From 0.3.0, each release carries the Obsidian Edition it was made for, in the `obsidian-edition` folder beside the
program, and a Python that runs its Loader: the picker's OBSIDIAN EDITION buttons work at once, with
nothing else to install. It is a separate program under its own licence (GPL 3, the folder's `LICENSE`).

**The version you played last starts again**, from the picker or with `--obsidian`. The program asks before another one
takes its place:

- **A newer one is there**, as after an update. The first OBSIDIAN EDITION button you press asks which to play, **New
  version** or **Old version**.
- **You have the same version in another folder too**, with a Journal or saves in it. It asks once: **Copy** brings them
  over, and **Other one** plays that one from then on. If you play the program's own both with a data folder and without,
  it asks about that too, since each has a Journal and named saves of its own.
- **The one you played last isn't there**, as on a drive that is off. A message says so, once. **Start anyway** plays
  without your files, and you are asked about them when the folder is back, also if you play another old version meanwhile.
  If you moved the whole games folder, the message names the one of the same name that is there now, and
  **Start anyway** goes on with that one.

**An older one is found** under any name in the program's folder, beside it, or beside the folder that holds it:
`C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.7`, say, for `C:\Games\Recompiled-0.3.1\darksun-recompiled`. So
is one that the program is unzipped into, one that came with an earlier release of it, and one that `dsun.ini` names.

**A newer one of your own is found** in the same places, under any name too. The mod that came with a newer release of this program
is left alone, though: it was made for that release. Yours is played instead of the program's. To go back to the program's, move yours away.
Your files stay in yours: nothing is copied from a newer version to an older one.

**New version** first copies what is yours from the old folder: the Loader's settings, both **Named saves** folders, the
**Journal**, `area-test-saves` and your own areas. From `dos` it takes the lists your saves need: `RAVITEMS.GFF`, and
`sl-area-items.json` and `wotr-area-items.json` for maps of your own. The old folder stays as it is. You are asked until
every file is in the new folder, the same byte for byte, and not again after that.

- Close the old version first. While it plays, or one of its files is being written, a message asks you to close it.
- With several other versions there, a list asks which one is yours. It shows each folder with its version and when it
  was last played, as far as its files tell. Only the one you pick is copied, or started with **Old version**. The
  others stay as they are, and you aren't asked about them again. If you picked the wrong one, delete
  `carried-over.txt` in the new folder and start again: the other one's files are then put beside those that are there.
- A file the new folder already has is kept, also one written there during the copy. If yours from the old folder is
  different, it is put beside it with `Older version -` before its name. So are your old options, if the new version was
  opened before you brought them over: to use them, close it and give them the name `settings.json`. An area map also gets `.kept` after it, so the
  mod doesn't load both. To use it, take that off and give the map a name of its own.
- If the new folder has named saves of its own already, all of the old folder's are named that way, since the Loader
  keeps one copy for each slot.
- If a file can't be copied, as with a full disk, the old version starts this time, and the next start asks again. So it
  does after a power cut in the middle of a copy. On a memory card or a network drive that may also leave files ending
  in `.tmp`. Once all is copied, you can delete them.
- If you go back to the old version for a while and then to the new one again, everything new in it is copied too. But the entries its
  Journal got in that time are kept in a file beside the new one's, `Older version - journal.jsonl`, and don't show: both number their entries, and the
  saves hold the numbers.
- A map that wasn't saved as the area editor was cut off isn't copied. The question tells you of it: open the old version's area
  editor once more, which offers you the map.
- What isn't copied either: the old version's crash reports, its logs, and copies of the program's own files that you changed.
- A drive that can't have a file's name gets it under a similar one: on a memory card, `Before Tyr 12:30.SAV` becomes
  `Before Tyr 12_30.SAV`.
- If some of your files are on a drive that isn't connected, or in a folder your account can't read, a message says so.
  **Start anyway** copies the rest and plays without them, and the next start asks again. If the drive is gone for good,
  remove the link to it from the old folder.
- If a map's test from the area editor was cut short in the old version, that one starts once more first, to put your
  own saves back.

**Old version** starts the one you had, now and next time. The picker shows its version if it is older than the
program's own. A release newer than the one you turned down asks again. To be asked sooner, delete the `oldmod=` line in
`dsun.ini`: what you have played in the old one since is then copied too. (A folder after the version there is one
that was away as you chose. You are asked again once it is back.) Leave the lines `mod=`, `mod2=` and so on. They
may be all that says where your files are. (`mod=own` is the one that came with the program.)

Without a data folder both versions use the same saves, in the game's folder. A game saved in the newer one may not load in the older.

With `--data` or `RECOMPLAUNCHER_DATA` (as RecompLauncher starts the program) the mod runs from a copy in
`obsidian-edition` under the data folder. An update of the program brings that copy up to date and keeps
what is yours in it: the Loader's settings, named saves, the Journal and your own areas (one that has the name of a new one of
the mod's becomes `Older version - NAME.json.kept`). A file of the mod's that is missing
from the copy, or a file of the Loader's program cut short, is put back at the next start. The mod's saves are in
`saves/shatteredlands-obsidian` and `saves/wakeofravager-obsidian`, apart from the unmodded games'. A save that
only your game folder has, or its `cloud_saves`, is copied there when the mod starts. If both have a save in one
slot, *Shattered Lands* gets the newer, and the Loader names the other. If you save in that slot in the game folder again,
say in DOSBox, the next start copies the new save, unless you have saved over the copy. The first copy stays beside it, with
`.BAK` after its name. The game folder itself is not changed.

### Installing the mod yourself

[Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) is a
mod for *Shattered Lands* and *Wake of the Ravager*, run through its Loader. It patches the game's
program and adds a resident helper that answers the patched code; the
Loader reads the helper's records to show a dice log and a combat log.

The mod's game is built by this program as well (the patched game and
the helper, translated together, beside the plain game), from the files the
mod's Loader makes from your own copy of the game into the mod's `dos`
folder the first time it starts the game. So, as in the quick start:
install the mod, start its *Start Obsidian Edition.bat* once (it installs Python if you have none),
then unzip this program into the mod's folder. The first
start of the mod's game on this program builds it (a few minutes), and so
does the first start after you update the mod to a release with a new
helper. Two ways to play from then on:

- **Through the Loader** (*Start Obsidian Edition.bat*): it starts this
  program instead of DOSBox, with its dice log and window attached as usual,
  when it has one: the program last named with `--recompiled`, or else
  `dsun.exe` found in its folder, or in a `darksun-recompiled...` folder beside it. Two things make it start an
  emulator instead. A DOSBox chosen under **What runs the game**, first on its Options tab,
  wins over a program found. And `py -3-64 -m dsloader launch --dosbox`, in
  a command prompt in the mod's folder, is remembered: the Loader looks for
  no program until one is named again with `py -3-64 -m dsloader launch
  --recompiled "C:\path\to\dsun.exe"`, which also names a program kept elsewhere.
- **From the program's picker** (`dsun.exe` double-clicked): its buttons
  marked OBSIDIAN EDITION hand the start to the Loader (its `launch`,
  naming this program with `--recompiled`, which wins over the engine
  chosen on the Options tab for that start): the game starts, and the
  Loader's window opens beside it with its dice log and Options tab. The
  picker finds the mod when the program's folder is inside the mod's
  (or the mod's folder is in `dsun.ini` as `mod=`: [the picker](#the-picker)).

In the wide view the Loader also hands the program the mod's own text: the
creation screen's panel on each race, class and kit, the item parchment's
rows, and on the inventory's sheet each member's classes (a priest's in its
sphere's colour) and kits, READ, and a thri-kreen's claw and bite THAC0.

The Loader's Options tab has a **Dark Sun Recompiled (from the next
start)** section for the settings only this program reads, in both games
([the mod's page on Dark Sun Recompiled](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#its-switches-on-the-options-tab)
describes each). A switch not left at its default is passed as its
variable: **Wide view** off as `DS_WIDE=0`, **Smooth scrolling** off as
`DS_WIDE_GLIDE=0`, **Map zoom at the start** as `DS_WIDE_ZOOM`, **Wake of
the Ravager's map edge** (20 or 15 times a second) as `DS_RAV_RIM_HZ`,
**Show FPS** as `DS_FPS=1 since` and the time you clicked it, **MT-32 ROMs** as `DS_MT32_ROMS`, **GUS patches** as `DS_GUS_PATCHES` and
**Full log** as `DS_LOG=full`. A switch left at its default passes
nothing: the program then uses a variable set by hand, if any, or else its own setting. For the
zoom, the frames a second, the ROMs, the patches and the log that setting is the `dsun.ini` line (`zoom=`, `fps=1`,
`mt32roms=`, `guspatches=`, `log=full`); the wide view, smooth scrolling and the map edge's rate
have no `dsun.ini` line, so their built-in default applies (on, on, every frame).

Started without its Loader the mod's game has only its files: the helper's
rules (kits, the creation screen's picks), the shadows, the dust, the
outfits on the map and the middle button's scrolling are all the Loader's
to switch on. `dsun.exe --mod "C:\path\to\obsidian-edition"` starts
it that way, for tests (`DS_RULES=<hex>` sets the rules); so does the
picker with `DS_NO_LOADER=1`. Then this program asks for the other game itself, and remembers it in `dsun.ini`
(`ds1=` or `ds2=`; `ds1files=` or `ds2files=` for a copy it can't play).

Each release of this program knows the mod's releases up to its own: with
a newer mod it still builds the mod's game, and the game may stop where it reaches a routine
that build did not find. If it knows no earlier release of the helper to go by, it shows
**Built, with a gap**. The next start
asks to build the game again with that routine in it.

The program builds the game the Loader prepared. A Loader choice that
changes the patched game (**Steady pace**, say) needs a build of its own:
the program keeps two builds of each mod game and starts at once when
either matches, else asks to build (**Build it**). So after building both
settings of Steady pace you can switch between them with no further build.
A choice held in the data files alone needs no build; when it takes effect (at once, at a first
visit to an area, at the next start) is in the **Takes effect** column of the mod's
[Options tab at a glance](https://github.com/daaki85/darksun-obsidian-edition/blob/main/obsidian-edition/LOADER.md#the-options-tab-at-a-glance). If a switch
still seems stuck, the picker's **Rebuild** builds the game again.

**Wake of the Ravager with the mod**: the mod's patched sequel
(`DSUNLOG2.EXE`) and its helper (`DSCLOG2.EXE`) are built the same way
(`build\ds2o`). The Loader starts it on this program when the program has
that build or can make it (its `builder` folder), and DOSBox otherwise; it
prepares the sequel's copies before each start, as for DOSBox, and converts the sequel's roster and
saves to its widened character sheets, which the sequel without the mod can't read ([Switching
engines or the mod](#switching-engines-or-the-mod)). The game reads the CD's files from the
same `cd` folder as the plain sequel ([Wake of the Ravager's
CD](#wake-of-the-ravagers-cd)), as drive F: (D: is the mod's folder).

## When something goes wrong

- **"No game found"** (a start with no picker: `--headless`, `DS_GAME`, or Linux with no
  display), or a game that stays *Not found yet* on the picker: the program did not find a
  `DSUN.EXE` of a known size in the folder it was given, beside itself, in `dsun.ini`, in GOG's
  usual folders, or in the folder you picked. Write the GOG game folder into `dsun.ini`, as `ds1=` (Shattered Lands) or
  `ds2=` (Wake of the Ravager) and the folder, or give it with `--game`, which starts the game without the mod. A `DSUN.EXE` of another size
  (another release, or a patched one) is not recognised, and the log
  names the size it saw.
- **"DARKSAVE.GFF to DARKRUN.GFF failed"** in the log, or a game that stops on a black window as it
  starts: the game couldn't copy its starting file. Either `DARKSAVE.GFF` and `CHARSAVE.GFF` aren't in the
  folder with `DSUN.EXE` (a game unpacked with `innoextract` has them only in `__support/save`: copy what is
  there into the game folder, leaving any file already in it), or the game folder can't be written to.
- **"The build stopped"**: the builder stopped. The message gives the builder's
  own reason, and its **Show the log** opens `build.log`, in the game's folder under
  `build` beside `dsun.exe`. A game folder the program can't read, a `build` folder it
  can't write (unzip the program somewhere other than `Program Files`), or
  a `builder` folder left out of the unzip are the usual causes. For the
  mod's game: start the mod once through its Loader first, so its `dos`
  folder is prepared. Report the `build.log` if it is none of those.
- **"The builder is missing"**: the `builder` folder was not unzipped with `dsun.exe`. Unzip the release
  again, whole.
- **"A game is already running"**: a game started from the same
  Obsidian Edition folder is still open. Close it, or go back to it.
- **The CD's files are missing** (Wake of the Ravager): the game folder
  has no `cd` folder and no `game.gog` to make it from. The game starts
  all the same, with no music and without the CD's speech and scenes. See
  [Wake of the Ravager's CD](#wake-of-the-ravagers-cd).
- **"The CD couldn't be unpacked"** (Wake of the Ravager): the first start
  could not unpack `game.gog` into the `cd` folder. The window says which
  of the two it was. *The game's CD image is damaged or not all there*:
  install the game again from GOG. *The files of the game's CD couldn't be written*: free
  100 MB on the disk of the folder it names (the game's folder, or the `--data` folder when one is
  given) and make sure the folder can be written. Then start the game again; it unpacks again.
- **The window opens and closes at once**: on Windows, send the logs
  beside `dsun.exe`: `dsun.log`, and for the Obsidian Edition from the
  picker also `dsun-picker.log` (the picker's part) and `loader.log` (what
  the Loader's Python said), with `play.log` from the mod's
  `obsidian-edition` folder. A Loader that stops as it starts (no Python
  that can run it) is said in a message with a **Show the log** button
  that opens `loader.log`; the mod's `Start Obsidian Edition.bat` checks
  its Python. On Linux the Loader's words go to `loader.log` beside `dsun`
  too. With `--data` or `RECOMPLAUNCHER_DATA`, `loader.log` is in that folder.
- **The game stops or the screen goes wrong**: on Windows the program's
  log is `dsun.log`, written beside `dsun.exe` on every start (on Linux,
  redirect its standard error to a file, see
  [Starting a game](#starting-a-game)). Do what you did again and keep
  that file. Lines saying `no function at ...` mean the game
  reached code that has not been translated yet; the addresses are also
  written to `misses.txt` in the game's build folder, and the next start
  offers to build the game again with them (**Just launch** plays the build you have, and asks again next time). Report the log, what you were doing, and which
  game, in the project's issue tracker.
- **The game freezes** (the window stops answering, or the picture stands still): wait ten
  seconds, as a slow scene is not a freeze, then keep `dsun.log`. A line `a map pass ran away`
  names the place in the game's code where the wide map's drawing gave up. Started from the
  Obsidian Edition's Loader, the Loader writes a freeze report of its own from the program's
  status record.
- **No sound**: the program uses the system's default sound device through
  SDL. On Linux, `SDL_AUDIODRIVER=pulseaudio` (or `alsa`) can pick a driver
  when the default fails.
- **The pointer does not match the mouse**: the game's pointer follows the
  mouse scaled to the picture; with the window resized to an unusual shape,
  the black bars around the picture are outside the game. If it is
  wrong in some other way, start the program once from a command prompt
  with `set DS_TRACE_MOUSE=1` first: the log then has a line per mouse
  movement with what Windows reported and what the game was given, and
  the game's own requests to the mouse driver.
- **The game quits with a message of its own** (such as a file it could
  not find): the window stays, sometimes black, until you press a key. The message is in the log.

## What is not there yet

- A play of either game from start to finish: past the opening areas only parts have been tried. Expect errors there and
  report them.
- Wake of the Ravager zoomed out to 2.5x or 2x: a still figure's idle movement in the outer map
  can lag a fraction of a second behind the game (the **A** key stops these movements).
- A CRT look: none. The display settings are four lines in `dsun.ini`
  (see [While you play](#while-you-play)); the window's size and full screen
  are remembered from the last run.
- MT-32 music needs the MT-32's ROMs, which are not free to ship. Without them the music is the
  next in [Sound](#sound)'s order: GUS patches if given, else the FM music.
