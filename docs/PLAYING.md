# Playing Dark Sun Recompiled

A how-to for players. It covers what you need, how to install and start the
program, how it behaves while you play, the Obsidian Edition mod, and what
to do when something goes wrong. How the program works inside is in
[DESIGN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md); where the project stands is in
[STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md).

**Read this first.** The project is an alpha. The opening areas of each game have been played through on it. Past them,
only some parts have been tried ([STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)
lists them), so it may stop with an error. Keep your DOSBox installation. The same saves
load in this program and in DOSBox, but each may read a different copy of them (see [Switching engines or the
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
**Build it** and wait a few minutes. Then the game starts by itself. You wait only this once: next time the game starts at once.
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

Obsidian Edition 3.0.0 needs Dark Sun Recompiled 0.3.0 or newer. With 0.2.7 or older, Shattered Lands stops when you load
a save, and the build of Wake of the Ravager never ends. Update the program and the mod together. Unzip the new program into a
folder of its own, not over the old one: `C:\Games\Recompiled-0.3.5`, say, with your old mod folder still in `C:\Games`.
When you click a game marked **OBSIDIAN EDITION**, it [asks which to play](#the-obsidian-edition-that-comes-with-it).
**New version** copies your options, Journal, named saves and own maps first.

![The question Bring your things into 3.0.0: this program came with Obsidian Edition 3.0.0, and you also have 2.21.7. Its buttons are Back, Old version and New version, which is lit](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/15-old-version.png)

If it doesn't ask, it didn't find the old folder: follow the mod's [upgrade
checklist](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#updating)
before you delete that folder.

To play a copy of the mod that you install yourself (with 0.2.7 or earlier of this program you have to):

1. Install the mod as its own README says: extract its zip the same way (for example into
   `C:\Games`). It needs Python; its *Start Obsidian Edition.bat* offers to install it.
2. Do step 3 above, but extract the zip **into the mod's folder** (the one with *Start Obsidian
   Edition.bat*) instead of `C:\Games`: type that folder in Extract All's window.

   ![Extract All's window with the mod's folder typed in: C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.5](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/11-mod-extract.png)

   ![The mod's folder in Explorer with the new darksun-recompiled folder in it, among the mod's own folders (art, docs, dos, dosbox-x, dsloader)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/12-mod-folder.png)

3. Open that `darksun-recompiled` folder, double-click `dsun`, and click a game marked
   **OBSIDIAN EDITION**: the window is the one in step 5's picture.

   The mod's Loader opens. The first time, the program builds the game with the mod: click **Build it** and wait.
   This takes a few minutes longer than building the game without the mod. Then the game starts beside the Loader, as it does in DOSBox.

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

Dark Sun Recompiled translates the game's own code into a program for your
computer. It emulates only what the game needs around it: DOS, the BIOS, the
VGA, the timer, the mouse and the sound card. The rules and the dice are still
the game's. One program, `dsun`, runs both games, but neither game is included.
It builds each game from your GOG installation's `DSUN.EXE` the first time you start it
([The first start](#the-first-start-building-the-game)), and reads the
game's data files from your GOG installation as you play.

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
- About 150 MB of free disk space where the program is, for both games and the party transfer (nearly 60 MB
  for each game). To play both games with the mod too, you need at least as much again.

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
`dsun --prepare` to build that game without a window. An Obsidian Edition tile asks for both games' folders. After that,
the tile goes straight into the game. The settings, build, log and saves are kept in RecompLauncher's data folder for the program (below).
Each game has two tiles: one with the [Obsidian Edition](#the-obsidian-edition-that-comes-with-it),
which opens the mod's Loader, and one as the game ships.
To start the AppImage by hand, unpack it first, because the program writes the game's build beside
itself and an AppImage mounted by FUSE is read-only:

```sh
chmod +x ~/Downloads/darksun-recompiled-linux-x64.AppImage
~/Downloads/darksun-recompiled-linux-x64.AppImage --appimage-extract
./squashfs-root/AppRun
```

The first build writes `build/<game>/game.so` beside `dsun`. Neither download needs FUSE, and neither needs
changes to the Steam Deck's read-only system partition.

Install your own copies of the games first. If the picker says a game isn't found, it may be in another Steam library or in a
Heroic folder you chose. Click the game, choose its folder (the one with `DSUN.EXE`), then click the game again. The folder window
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

The program you download holds only this project's own code. Nothing of the
games is in it. Each game's code is made on your computer, from your own copy, the
first time you start that game:

1. A box asks whether to build the game from your copy. Click **Build it**, or **Not now** to stop. If the other game is installed too,
   **Build both** builds one after the other. Then you choose what to play, in the picker or, with the Obsidian Edition, in its Loader. With
   the keyboard, Left and Right move the gold outline and arrow, and Return presses the button they mark.
2. A window shows the builder's steps: it reads the game's `DSUN.EXE`,
   finds its routines, translates them to C, translates the sound drivers,
   and compiles the result with GCC (bundled on Windows, and on Linux from 0.3.0).
   If GCC fails, the builder tries TinyCC. That takes only seconds, but the game then runs at about a third of the speed. On a slow PC that
   can be slower than in DOSBox.
   The window shows how far the build is, the step it is on, the time so far and, once it can tell, a rough time left. As long as the
   meter moves, it is still working. The mod's Loader shows the same in its status line. Escape hides the window, but the build
   goes on, and the game comes up when it is done.
3. The game starts. Next time it starts at once.

![The build question for Shattered Lands with the Obsidian Edition: Not now, Build both and Build it on stone buttons, Build it marked with the gold outline and arrow as the one Return presses](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/build-question-hover.png)

![The picker with both games found and all built but Wake of the Ravager with the mod (row 2 says Build), under three headings: Obsidian Edition (rows 1 and 2, the two games with the mod, marked OBSIDIAN EDITION), Without the mod (rows 3 and 4, the two games as they ship) and Transfer a party (row 5, Obsidian Loader, and row 6, SSI transfer). The mouse is over row 1, lit, and row 3 has the gold outline and arrow as Return's choice](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/picker-hover.png)

The picker says what each button does. **Launch** means the game is built
and starts at once. **Build** means it has to be built first. A built
game has a small **Rebuild** button at its right. Click it, or press R while
the game's button is lit, and the program asks whether to build the game again.
To play the game as it is, choose **Just launch** in that question.

How long a first build takes depends on the computer and the game: expect a few minutes for
a game, longer for a game with the mod, under a minute for the party transfer. The progress line
says how far it has got. Each build needs room for the game it makes (nearly 60 MB, more for the
mod's) beside the program. Measured times, dated, are kept in
[research/FIRST-BUILD-TIMES.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/research/FIRST-BUILD-TIMES.md).

**Where it goes.** Each game has a folder in `build` beside the program, or in the data folder if you use one (`--data`, or RecompLauncher).
`ds1` and `ds2` are the two games, `ds1o` and `ds2o` the games with the Obsidian Edition, and `ct` the party transfer. In each are the memory
image, the translated code and the finished game, `game.dll` on Windows and `game.so` on Linux. Nothing is downloaded, and nothing is sent
anywhere.

**When it builds again.** The program asks to build a game again after some updates: of the mod, if its helper is new, or of this program, if it
needs newer game code. For example, 0.3.0 has to build every game again that 0.2.7 or earlier built. The program also asks when the
`DSUN.EXE` of a game without the mod has changed. To build a game again yourself, press **Rebuild** in the picker, or start `dsun --rebuild` once (for a game
without the mod). Both ask first. Don't delete the folder you installed the game in: your saves can be there.

**If a build fails** or you stop it, the game you had stays as it was, and a message tells you why. For more, look in `build.log` in the game's
folder in `build`.

## Starting a game

### The picker

Started with no option, the program opens the picker. Choose your game: under **Obsidian Edition**
to play *Shattered Lands* or *Wake of the Ravager* with the mod (each button marked OBSIDIAN
EDITION), or under **Without the mod** to play it as GOG ships it. Click a button, or press its
number and then Return. A gold outline and arrow mark the button that Return presses. Click **Exit** or press Escape
to close the picker.

The picker, build question, messages and Building window have no title bar. On Windows you see the
desktop around the stone and around the picker's fire. On Linux these windows are plain rectangles,
with black around the stone. Drag anywhere on the artwork
except a button to move the window. Escape hides the Building window while the build continues.

When both games are found, a third heading, **Transfer a party**, follows. With the mod it has
**Obsidian Loader** (the mod Loader's transfer, for a party played with the mod) and **SSI
transfer** (SSI's own utility, for a party from the original game); without the mod, **SSI
transfer** alone (see [Taking a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager)).

When a newer version of the program is out, a line at the foot says so. **Open its page** (or N) opens the download page in
your browser; the program downloads and changes nothing itself. It asks GitHub for the newest version's number each time the
picker opens, and sends nothing about you. With no internet there is no line, and no start waits for one. **Stop telling
me** stops the program from asking GitHub and showing the line. The mod's Loader stops too, when you open it from this program. To have them back, delete the
line `newversion=0` from `dsun.ini`. RecompLauncher brings new versions itself, so the program doesn't look for one when RecompLauncher starts it, or when you
start it with `--data`.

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
marked *Not found yet* on the picker. Click its button and a window asks for its folder, which is then remembered.
(On Linux that window is zenity's or kdialog's. With neither installed the click does nothing, so [write the folder into
`dsun.ini`](#installing-on-linux).) The picker lights the button chosen last time (`pick=` in `dsun.ini`).

### Starting without the picker

These skip the picker:

- `dsun --game <folder>` (or `dsun --game=<folder>`) starts the game in that folder, without the mod.
- `--game-ds1=<folder>` and `--game-ds2=<folder>` (what RecompLauncher's tiles use) do the same, and
  the folder must be that game's: *Shattered Lands* for `ds1`, *Wake of the Ravager* for `ds2`. With
  the two swapped the program says which game the folder holds, and starts nothing.
- `dsun --prepare --game=<folder>` (RecompLauncher's setup step) builds the game without
  a window. It prints `progress 0.NN <text>` lines as it goes, or `progress 1 Already built` if the
  build is up to date.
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
called `cd` inside the game folder. This makes 264 files (90 MB) and takes a few seconds. From then
on that folder is the game's drive D:. With `--data` or `RECOMPLAUNCHER_DATA` the CD is unpacked
into `cache/ds2` under the data folder instead, so the game folder stays untouched. If the game folder
has a `cd` folder already, the program reads that one. You don't have to install anything for this, but the program must be able to write in the folder it unpacks into. The log says
`unpacking the CD's files from ... (once)` when it does it, and `no .../cd
and no game.gog: the CD's files are missing` when it finds neither. If
the unpacking fails, the game does not start without its CD: a window,
**The CD couldn't be unpacked**, says whether `game.gog` is damaged or the
folder could not be written, and the next start unpacks again. (With no `game.gog` at all it does start, with no
music and without the CD's speech and scenes.)

## While you play

### The wide map

Both games show their map in a 16:9 window, with the game's own controls at their usual size in the middle. For the original 4:3 picture, set
`DS_WIDE=0`, or switch off **Wide view** in the mod's Loader.

- **Zoom** with the mouse wheel while you walk or fight: forward to come closer, back to see more. There are five steps, 2, 2.5, 3, 4 and 5
  times the size of the game's dots on a screen 1080 dots high. You start at 3, and at 5 you see little more than in the original. The controls and
  the combat log keep their size. While a window is open the wheel does nothing, and over the combat log it scrolls the log.
- **Scroll** by putting the pointer at the window's edge, or hold the wheel down and drag. The map glides. `DS_WIDE_GLIDE=0` moves it in the
  game's own small steps instead.
- **The map stays where you put it**, also when the party walks out of the picture or somebody acts out of sight. **H** brings it to the leader.
- **Night, dusk, rooms, torches and lanterns** are lit in full color with the Obsidian Edition, and a flame's light fades out softly.
  `DS_WIDE_LIGHT=0` keeps to the game's own 256 colors, as in DOSBox.
- **Every light reaches as far as the *Player's Handbook* says**, with the Obsidian Edition: a torch 3 squares, a lantern 6, continual light 12.
  At night a target in that light, friend or foe, is hit without the penalty for the dark. `DS_WIDE_GLOW=0` keeps the lights as in DOSBox,
  and so does `DS_WIDE_LIGHT=0`.
- **Shadows, dust and hidden figures** are soft, with the Obsidian Edition: a shadow is a darker shade of the ground it falls on, a puff of dust is a
  cloud and not a pattern of dots. `DS_WIDE_SOFT=0` draws them in the game's own 256 colors, and so does `DS_WIDE_LIGHT=0`.
- **The party in Wake of the Ravager** has the same colors as in Shattered Lands, with the Obsidian Edition. `DS_WIDE_OWN=0` shows the closest
  match among the sequel's 256 colors instead.
- **Wake of the Ravager's map** is lighter and a little warmer with the Obsidian Edition, closer to Shattered Lands. People and creatures keep
  their colors. `DS_WIDE_LIFT=0` leaves the map as dark as in DOSBox, and so does `DS_WIDE_LIGHT=0`.
- **Magic items** shine in more than the game's 256 colors, with the Obsidian Edition: a glint runs along a weapon, a shield or armor, and
  the color of a named item flickers, ripples, swells or sparks. `DS_WIDE_SHINE=0` keeps the game's own shine.
- **The talk faces and inventory paintings** are painted in many more colors than the games' 256, with the Obsidian Edition.
  `DS_WIDE_PAINT=0` keeps the old ones.
- **The maps of both games** have more shades of color than the games' 256: lava and fires glow, water has depth, cliffs look taller, and sand and
  stone vary a little. Every dot stays where it was drawn. `DS_WIDE_RICH=0` keeps the old colors, and so do `DS_WIDE_SOFT=0` and `DS_WIDE_LIGHT=0`.
- **Click anywhere on the map** to walk there, up to 80 squares. The party goes round what is in the way, but a closed area stops it, as in the
  original game. A right click changes the pointer.
- **The look pointer** reaches 20 squares, but not through walls. A red ring marks whoever it can't reach. In a fight, or with a spell or a
  shot, the map may scroll to the spot before your click counts.
- **With the Obsidian Edition**, the combat log is at the bottom right. Hold **Alt** to see what you can use, in the whole picture, and click
  a name to go to it.

The inventory, shops and conversations have wide layouts of their own. With the mod, making a character has one too, and its **SPELLS**,
**PSIONICS** and **WEAPONS** buttons open the game's own windows before you click DONE. Every other window shows at its usual size over the
darkened map. The title, the main menu and the scenes of the story are in the middle of the window.

### The window

- **Move it** by its stone title bar, and **resize it** by its edges or corners. Without the mod you can also hold **Alt** and drag the picture.
- **F11** or **Alt+Enter** switches to full screen and back.
- The two buttons on the bar minimise the game and close it. **Closing it, or Alt+F4, ends the game at once without saving.**
- A window that is too big for your screen is made smaller to fit.

The program remembers the size, full screen and the zoom in `dsun.ini`, the file beside it (`window=960x540`, `fullscreen=0`, `zoom=3`).
`DS_WIDE_ZOOM=2` to `5` starts at that zoom instead. The line `scale=linear` makes the picture smooth, and `scale=nearest`, the default, keeps
its dots sharp. If you start from the mod's Loader, its **Game window** choice decides the size and full screen (`DS_WINDOW=WxH`,
`DS_FULLSCREEN=0|1`).

### Frames a second

**F12** shows two numbers in the upper left corner, and hides them again. On a [controller](#with-a-controller), hold RT and press the left stick.

- **FPS** is how many pictures the window shows a second, up to your screen's own rate. If it is low, your computer can't keep up or is saving
  power.
- **Game** is how many new pictures the game made in that second. That is up to about 70 while the party walks, and few when little moves.

They are off at first. The program remembers your choice in `dsun.ini` (`fps=1`). If `DS_FPS=0|1` is set, that decides instead. The Loader's
**Show FPS** box decides until you press F12. After that your F12 choice holds, until you click the box again.

### Mouse, keys and speed

- **The pointer** is the game's own. Over the title bar, the window's edges and any black bars you see your desktop's pointer instead. The right
  button opens the games' small menus. On the list of characters, for example, a right click on a place gives NEW, ADD and CANCEL. In a shop,
  the thing under the pointer shows its name.
- **The keys** are those in the games' manuals, such as Escape for the menu and E for Effects. **A** or **F6** stops the animations and starts
  them again. With the mod, that includes the [people and creatures who move while they
  stand](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#figures-that-move-while-they-stand).
  On a controller, A is a click instead. Hold **Shift** as Wake of the Ravager starts to skip its intro.
- **The game's speed** is the original's, however fast your computer is.

### The mod's own pages

The Obsidian Edition adds the Journal, a world map to travel by, a page of the keys and the Merchants' Calendar. You open them from the game
menu (Escape), and outside a fight also the calendar with a click on the date in the combat log. The game waits while you read. **Done** or
Escape closes the page. [Playing with the
mod](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md) tells how each
works. They need the mod's 3.0.0 or later, started through its Loader.

### With a controller

From 0.3.0 both games, with the Obsidian Edition or without, can be played with a game controller: Xbox, PlayStation
and most others, and the built-in one of a handheld such as the ROG Ally or the Steam Deck. Plug it in before or while you play; there
is nothing to switch on. The mouse and the keys go on working beside it. The names below are an Xbox controller's.
In versions newer than 0.3.0, with an Obsidian Edition newer than 3.0.0, the game lists the buttons too while a controller is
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

On [the mod's own pages](#the-mods-own-pages) (the Journal, the world map, the calendar, Keys) the D-pad does what the arrow
keys do, and the right stick turns the page's list. If you moved the left stick last, A is a click. Otherwise A is Enter.
Start is Enter too, and B closes the page. The other buttons do nothing there.

- **ROG Ally**: set **Control Mode** to **Gamepad** in the Command Center. In Desktop mode the Ally makes its
  buttons act as a mouse and a keyboard, and in Auto it may choose that mode for a game it doesn't know. To tell which
  mode it is in, see which stick moves the pointer: the left one in Gamepad, the right one in Desktop. The game also shows
  a short tip at the top of the picture when it notices Desktop mode.
- **Through Steam**: choose the **Gamepad** template in Steam's controller settings for the game, or both Steam and the
  program would move the pointer.
- **Settings**, lines of `dsun.ini` beside the program: `controller=0` switches it off, `controllerspeed=50` to `200` is
  the pointer's speed (`100` at first), and `controllerswap=1` swaps A and B. If `DS_CONTROLLER=0|1` is set, it
  decides instead of `controller=`.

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
game's folder is left untouched. What the game writes goes to the saves folder. If the saves folder
doesn't have a save, the program reads the one in the game folder. It never deletes or renames the copy in the
game folder (the games' save windows have no button for either). If the game ever does delete or rename such a
save, a small file such as `SAVE01.SAV.deleted` in the saves folder keeps the copy in the game folder out of the
game's list. Delete that small file to see the save again. If the program can't write in the saves folder, it says so and doesn't start
the game. The files kept in the saves folder are
`SAVE01.SAV` to `SAVE10.SAV` (and the mod's `SAVB`, `SAVC`, `SAVD` and `SAVQ` pages),
`CHARSAVE.GFF`, `DARKSAVE.GFF` and `DARKRUN.GFF`. The Obsidian Edition's saves are in
[folders of their own](#the-obsidian-edition-that-comes-with-it).

**Your older save is safe while the game writes a new one.** The new one takes its place only when it is whole, so a full disk, a crash or a
power cut doesn't harm it. You may then find a file ending in `.new`, which you can delete. If a cloud drive has put a save of its own in the slot
meanwhile, that one is kept as `SAVE01.SAV.other`.

**If a save can't be written**, a message tells you, even while you are closing the game. Make room on the disk, unlock a read-only file or
close the program that uses it, and choose **Try again**. **Give up** goes on without that save.

**If a save came out damaged**, a message tells you that too. In the original games this can happen after a save that failed, and they
don't notice. Choose **Keep older**, then save once more. If the message comes again, close the game, start it again and load your last save.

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
| *Shattered Lands*: from the Obsidian Edition to the game without it | The game without the mod reads only page 1 of the save window (`SAVE01.SAV` to `SAVE10.SAV`). It can't read a save that holds any of the mod's items. The mod's other pages (`SAVB`, `SAVC`, `SAVD`, and QUICK's `SAVQ`) need the mod. |
| *Wake of the Ravager*: from the Obsidian Edition to the game without it, on either engine | Each start from the mod's Loader converts the sequel's roster and saves to its wider character sheets, which the game without the mod can't read. Keep starting the sequel from the Loader until you have converted them back with it ([your sequel saves are converted](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RAVAGER.md#your-sequel-saves-are-converted)), and do that before you delete the Loader. Converting back drops the weapon specialties. |

If your saves look empty or older than you left them, don't save into that slot: follow the mod's
[My saves look empty](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#troubleshooting)
(its Troubleshooting list) and [Where your saves
are](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#where-your-saves-are).

## Sound

The game sounds as it would with an AdLib and a Sound Blaster card. Music plays
through the game's own AdLib driver on an emulated OPL3 chip. Speech and effects
play through an emulated Sound Blaster. *Wake of the Ravager*'s music is CD audio,
played from GOG's OGG files. There are no sound settings: the game's own
`SOUND.CFG` is ignored (GOG's Shattered Lands copy selects an MT-32 whose instrument file GOG
does not ship). *Shattered Lands*' music comes from the first of these that is usable:

1. an MT-32, when the program is given its ROMs ([MT-32 music](#mt-32-music));
2. a Gravis UltraSound, when it is given the card's patches
   ([Gravis UltraSound music](#gravis-ultrasound-music));
3. otherwise the FM music, on AdLib plus Sound Blaster.

A General MIDI synthesizer or MIDI device on the computer is not used.

Everything is as loud as in GOG's DOSBox (0.74, as GOG sets it up):

- **Speech and effects** follow the SOUND EFFECT VOLUME bar in the game menu. Both games start
  with the bar at half, where an effect plays about 21 dB quieter than its recording. The mod's Loader starts
  Wake of the Ravager with the bar full, so that its speech is as loud as its music.
- **The FM music** plays at the level DOSBox gives the chip.
- **The CD's music** plays as it was recorded. No volume bar changes it, in DOSBox or here.

On Linux, ALSA may print a few configuration errors at start when no sound
device is configured; they are harmless.

### MT-32 music

(With the Obsidian Edition, **MT-32 ROMs** and **GUS patches** on its Loader's Options tab do what the
`dsun.ini` lines below do.)

The games' music was written for the Roland MT-32, and GOG's Shattered Lands copy
even asks for one. The program has an MT-32 emulator (Munt's mt32emu). To use it
you need the ROMs of an MT-32. They belong to Roland, so they are not included.
Without them the program plays FM music, the Sound Blaster Pro kind that GOG sets Wake of the Ravager up with.

1. Put `MT32_CONTROL.ROM` and `MT32_PCM.ROM` (or a CM-32L's
   `CM32L_CONTROL.ROM` and `CM32L_PCM.ROM`) in a folder of your own.
2. Add a line to `dsun.ini` beside the program: `mt32roms=C:\path\to\the\folder`.
3. Start the program. If the ROMs work, the `[mt32]` line in the log says so and the
   music comes from the MT-32. The program still never reads the game's `SOUND.CFG`.

Without the line, or with the files missing, the music is the next in the
[order above](#sound): the GUS patches when they are given, else the FM music.

### Gravis UltraSound music

Shattered Lands also came with music for the Gravis UltraSound card. It is General MIDI
music, played with the card's instrument files ("patches") by Gravis's UltraMID program. This
program does the work of the card and of UltraMID, and plays that music from GUS
patch files (`.pat`) that you supply. None are included. Either kind works:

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
   and the music comes from them. If a patch is missing from the folder, the program plays the substitute that the
   UltraMID map names (as a card with less memory would), or another instrument of
   the same family.

If you give the program an MT-32's ROMs as well, it uses the MT-32. *Wake of the Ravager*'s
music is CD audio, so the `guspatches=` line changes nothing there. The synthesizer plays a
patch's samples, loops and volume envelope; it has no vibrato, tremolo, reverb
or chorus.

## Taking a party to Wake of the Ravager

*Wake of the Ravager* can start with the characters of a *Shattered Lands*
save. There are two ways, and which to use depends on the party:

- **A party from the Obsidian Edition** (its own items, kits and weapon specialties): the
  picker's **Obsidian Loader**, under *Transfer a party* and marked OBSIDIAN EDITION. It keeps the mod's
  items, kits and weapon specialties, and needs Obsidian Edition 2.21.6 or later. It does the same as **Take the party to Wake of the Ravager...** in the mod's Loader. The Loader asks
  which *Shattered Lands* save to use. If the sequel's roster already has characters of the same names, it asks
  whether to replace them. It puts the party into that roster with the mod's own items, kits, weapon specialties,
  ages and ceramic pieces, and shows what came across. Weapons made by a spell stay behind. Close that window
  and the picker is back: start *Wake of the Ravager* with the Obsidian Edition and **ADD** the characters on
  its CREATE CHARACTERS screen. SSI's utility knows only the original game, and turns the mod's items into
  money bags.
- **A party from the game as GOG ships it**: SSI's utility, below (the picker's **SSI
  transfer**, which says *original items only* when the mod is there).

SSI's utility, `CHARTRAN.EXE` in the *Wake of the Ravager*
folder, is built into the program too. Start it with both games installed
where the program finds them (see [Starting a game](#starting-a-game)):
when it finds both, its picker offers **SSI transfer** under *Transfer a party*. Or from a command prompt:

```
dsun.exe --transfer
dsun.exe --transfer --ds1 "C:\GOG Games\Dark Sun Shattered Lands" --ds2 "C:\GOG Games\Dark Sun Wake of the Ravager"
```

The utility is SSI's original DOS program, shown as text in the same window:

1. It shows the two game folders as `C:\DSUN` and `C:\RAVAGER`. Those are its names
   for the two folders above, whatever they are really called. Press **Enter** to accept them.
2. It lists the saves it found in the *Shattered Lands* folder, with a letter for each.
   Press the letter of the save you want.
3. It copies that save's characters into *Wake of the Ravager*'s roster, the
   `CHARSAVE.GFF` in its folder. It prints their names, and a note that not every item
   and spell exists in the sequel. Those that don't become money or something similar.
   Then it ends by itself.

The sequel's CREATE CHARACTER screen then offers the characters. The utility writes the same
roster here as in DOSBox, byte for byte, so the party is the same.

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
  over, and **Other one** plays the version in that folder from then on. If you have played the mod that came with the program both
  with a data folder and without one, it asks about that too, because each has its own Journal and named saves.
- **The one you played last isn't there**, for example because its drive is off. A message tells you once. **Start anyway** plays without your
  files, and the program asks about them when the folder is back, even if you have played another old version meanwhile. If you moved the
  whole games folder, the message names the folder it found in the new place, and **Start anyway** goes on with that one.

**Where it looks for an older one.** The folder can have any name. It can be in the program's folder, beside it, or beside the folder that holds
it: `C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.7`, for example, if the program is in
`C:\Games\Recompiled-0.3.5\darksun-recompiled`. The program also finds three others: a copy of the mod that you unzipped the program into, a copy
that came with an earlier release of the program, and a copy that `dsun.ini` names.

**If you have a newer one of your own** in one of these places, that one is played instead of the program's. To go back to the program's, move
yours away. Your files stay in yours, because nothing is copied from a newer version to an older one. A mod that came with a newer release of
this program doesn't count, since it was made for that release.

**New version** first copies what is yours from the old folder: the Loader's settings, both **Named saves** folders, the
**Journal**, `area-test-saves` and your own areas. From `dos` it takes the lists your saves need: `RAVITEMS.GFF`, and
`sl-area-items.json` and `wotr-area-items.json` for maps of your own. The old folder stays as it is. You are asked until
every file is in the new folder, the same byte for byte, and not again after that.

- Close the old version first. While it plays, or one of its files is being written, a message asks you to close it.
- If you have several other versions, a list asks which one is yours. It shows each folder with its version and, if its files tell, when you
  last played it. The program copies or starts only the one you pick, and doesn't ask about the others again. If you picked the wrong one,
  delete `carried-over.txt` in the new folder and start again. The other one's files are then put beside those that are there.
- A file that is already in the new folder is never replaced. If the old folder has a different file of the same name, the old
  file is put beside the new one, with `Older version -` before its name.
- That can happen to your options, if you opened the new version before you brought them over. To use the old ones, close the mod and rename
  them to `settings.json`.
- An area map that is put beside another also gets `.kept` after its name, so that the mod doesn't load both. To use it, take that off and give
  the map a name of its own.
- If the new folder already has named saves, all the named saves from the old folder get `Older version -` before their
  names, because the Loader keeps one copy for each slot.
- If a file can't be copied, for example because the disk is full, the old version starts this time, and the next start asks again. The same
  happens after a power cut during the copy. On a memory card or a network drive you may then find files ending in `.tmp`, which you can delete
  once everything is copied.
- If you go back to the old version for a while and then return to the new one, everything new in it is copied too. Only the Journal's new
  entries stay apart. They go into a file beside the new Journal, `Older version - journal.jsonl`, and don't show in the game. The
  two can't be joined, because both number their entries and your saves hold the numbers.
- If the area editor was cut off before you saved a map, that map isn't copied. The question tells you about it. Open the old
  version's area editor once more, and it offers you the map.
- What isn't copied either: the old version's crash reports, its logs, and copies of the program's own files that you changed.
- Some drives don't allow every file name. The file then gets a similar name: on a memory card, `Before Tyr 12:30.SAV` becomes
  `Before Tyr 12_30.SAV`.
- If some of your files are on a drive that isn't connected, or in a folder your account can't read, a message says so.
  **Start anyway** copies the rest and plays without them, and the next start asks again. If the drive is gone for good,
  remove the link to it from the old folder.
- If you were testing a map from the old version's area editor and the test was cut short, the old version starts once more
  first, to put your own saves back.

**Old version** starts the one you had, now and next time. The picker shows its version if it is older than the program's own. The program asks
again when a newer release comes. To be asked sooner, delete the `oldmod=` line in `dsun.ini`. What you have played in the old one since is then
copied too. Don't delete the lines `mod=`, `mod2=` and so on, because they may be the only record of where your files are.

Without a data folder both versions use the same saves, in the game's folder. A game saved in the newer one may not load in the older.

With `--data` or `RECOMPLAUNCHER_DATA` (as RecompLauncher starts the program) the mod runs from a copy in
`obsidian-edition` under the data folder. An update of the program brings that copy up to date and keeps
what is yours in it: the Loader's settings, named saves, the Journal and your own areas. If the mod has a new area with the same
name as one of yours, yours becomes `Older version - NAME.json.kept`. If one of the mod's files is missing
from the copy, or one of the Loader's program files is cut short, the program puts it back at the next start. The mod's saves are in
`saves/shatteredlands-obsidian` and `saves/wakeofravager-obsidian`, apart from the unmodded games'. A save that
only your game folder has, or its `cloud_saves`, is copied there when the mod starts. If both have a save in one
slot, *Shattered Lands* gets the newer, and the Loader names the other. If you save in that slot in the game folder again,
say in DOSBox, the next start copies the new save and keeps the first copy beside it, with
`.BAK` after its name. If you have saved over the copy yourself, nothing is copied. The game folder itself is not changed.

### Installing the mod yourself

[Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) is a
mod for *Shattered Lands* and *Wake of the Ravager*, run through its Loader. It changes the game's
program and adds a small program of its own, the helper, that runs beside the game. The
Loader reads what the helper records, and shows it as a dice log and a combat log.

This program builds the game with the mod as well, separately from the game without it. For
that it needs files that the mod's Loader makes from your own copy of the game. The Loader puts them in the
mod's `dos` folder the first time it starts the game. So, as in the quick start:
install the mod, start its *Start Obsidian Edition.bat* once (it installs Python if you have none),
then unzip this program into the mod's folder. The first
start of the mod's game on this program builds it (a few minutes), and so
does the first start after you update the mod to a release with a new
helper. Two ways to play from then on:

- **Through the Loader** (*Start Obsidian Edition.bat*): if the Loader finds this
  program, it starts the game on it instead of on DOSBox, with its dice log and window as usual.
  It uses the program last named with `--recompiled`, or else a
  `dsun.exe` in its folder or in a `darksun-recompiled...` folder beside it. Two things make it start an
  emulator instead:
  - You chose a DOSBox under **What runs the game**, first on its Options tab.
  - You ran `py -3-64 -m dsloader launch --dosbox` in a command prompt in the mod's folder. The Loader
    remembers this and stops looking for this program. To go back, run `py -3-64 -m dsloader launch
    --recompiled "C:\path\to\dsun.exe"`. The same command names a program you keep somewhere else.
- **From the program's picker** (`dsun.exe` double-clicked): its buttons
  marked OBSIDIAN EDITION start the mod's Loader. The Loader runs the game on this
  program, whatever is chosen under **What runs the game** on its Options tab. The game starts, and the
  Loader's window opens beside it with its dice log and Options tab. The
  picker finds the mod when the program's folder is inside the mod's
  (or the mod's folder is in `dsun.ini` as `mod=`: [the picker](#the-picker)).

In the wide view the program also shows text from the mod:

- when you make a character, a panel about each race, class and kit;
- the rows on an item's parchment;
- on the character sheet in the inventory, each member's classes and kits (a priest's class in the
  color of its sphere), READ, and a thri-kreen's THAC0 with claws and bite.

The Loader's Options tab has a **Dark Sun Recompiled (from the next
start)** section for the settings only this program reads, in both games
([the mod's page on Dark Sun Recompiled](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#its-switches-on-the-options-tab)
describes each). A switch not left at its default is passed as its
variable: **Wide view** off as `DS_WIDE=0`, **Smooth scrolling** off as
`DS_WIDE_GLIDE=0`, **Full color light** off as `DS_WIDE_LIGHT=0`, **Lighter map in
Wake of the Ravager** off as `DS_WIDE_LIFT=0`, **Richer map colors** off as `DS_WIDE_RICH=0`, **Map zoom at the start** as `DS_WIDE_ZOOM`, **Wake of
the Ravager's map edge** (20 or 15 times a second) as `DS_RAV_RIM_HZ`,
**Show FPS** as `DS_FPS=1 since` and the time you clicked it, **MT-32 ROMs** as `DS_MT32_ROMS`, **GUS patches** as `DS_GUS_PATCHES` and
**Full log** as `DS_LOG=full`. A switch left at its default passes
nothing: the program then uses a variable set by hand, if any, or else its own setting. For the
zoom, the frames a second, the ROMs, the patches and the log that setting is the `dsun.ini` line (`zoom=`, `fps=1`,
`mt32roms=`, `guspatches=`, `log=full`); the wide view, smooth scrolling, the full color light and the map edge's rate
have no `dsun.ini` line, so their built-in default applies (on, on, on, every frame).

Without the Loader, the game with the mod lacks everything the Loader switches on: the kits and the
rest of the mod's rules, the choices on the creation screen, the shadows, the dust, the
outfits on the map and scrolling with the middle button. For tests you can start it that way with
`dsun.exe --mod "C:\path\to\obsidian-edition"` (`DS_RULES=<hex>` sets the rules), or from the
picker with `DS_NO_LOADER=1`. Then this program asks for the other game itself, and remembers it in `dsun.ini`
(`ds1=` or `ds2=`; `ds1files=` or `ds2files=` for a copy it can't play).

Each release of this program knows the releases of the mod that came out before it. With
a newer mod it still builds the game, but the build may lack a part of the game's code, and the game stops
when it reaches that part. The next start asks to build the game again with the missing part in it.
If the program can't use what it knows of the mod's earlier releases either, it warns you with the message
**The game may stop partway**.

The program builds the game the Loader prepared. A Loader choice that
changes the patched game (**Steady pace**, say) needs a build of its own:
the program keeps two builds of each game with the mod. If one of them matches your choice, the game starts at
once. If not, the program asks to build it (**Build it**). So after building both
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
  usual folders, or in the folder you picked. Write the GOG game folder into `dsun.ini`: `ds1=` and the folder for Shattered Lands,
  `ds2=` and the folder for Wake of the Ravager. Or give the folder with `--game`, which starts the game without the mod. A `DSUN.EXE` of another size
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
  `obsidian-edition` folder. If the Loader stops as it starts, because it finds no Python
  that can run it, a message tells you. Its **Show the log** button
  opens `loader.log`. The mod's `Start Obsidian Edition.bat` checks
  its Python. On Linux the Loader's output goes to `loader.log` beside `dsun`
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
  seconds, because it may only be a slow scene. Then keep `dsun.log` and report it. If it has a line with
  `a map pass ran away`, the wide map's drawing got stuck, and the line says where. If you started the game from the
  Obsidian Edition's Loader, the Loader also writes a freeze report.
- **No sound**: the program uses the system's default sound device through
  SDL. On Linux, `SDL_AUDIODRIVER=pulseaudio` (or `alsa`) can pick a driver
  when the default fails.
- **The pointer does not match the mouse**: if you made the window an unusual shape,
  there are black bars around the picture. They are not part of the game, so the game's
  pointer stops at the edge of the picture. If it is
  wrong in some other way, start the program once from a command prompt
  with `set DS_TRACE_MOUSE=1` first: the log then has a line per mouse
  movement with what Windows reported and what the game was given, and
  the game's own requests to the mouse driver.
- **The game quits with a message of its own** (such as a file it could
  not find): the window stays, sometimes black, until you press a key. The message is in the log.

## What is not there yet

- Nobody has yet played either game from start to finish on this program. Past the opening areas only parts have been tried. Expect errors
  there and report them.
- Wake of the Ravager zoomed out to 2.5x or 2x: a still figure's idle movement in the outer map
  can lag a fraction of a second behind the game (the **A** key stops these movements).
- There is no option to make the picture look like an old CRT screen. The display settings are four lines in `dsun.ini`
  (see [While you play](#while-you-play)). The program remembers the window's size and full screen
  from the last time.
- MT-32 music needs the MT-32's ROMs, which are not free to ship. Without them the music is the
  next in [Sound](#sound)'s order: GUS patches if given, else the FM music.
