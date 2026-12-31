# Playing Dark Sun Recompiled

A guide for players. The copy in your download matches the version you have. The one on GitHub may already describe the
next version.

**This is an alpha.** The opening areas of each game have been played through on it. Past them, only some parts have been
tried ([which parts](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)), so it may stop
with an error. Keep your DOSBox installation.

## Before you play

1. **Copy each installed game's whole folder** somewhere safe. It is the folder with `DSUN.EXE` in it. The copy must include
   the folder `cloud_saves`, if there is one.
2. **If a slot looks empty, or older than you remember, don't save over it.** This program and DOSBox can read different
   copies of the same slot. [Find the newer copy](#where-your-saves-are) first.
3. **With the Obsidian Edition, *Wake of the Ravager*'s saves are converted** each time you start that game. The game without
   the mod can't read them after that. The mod's Loader can [convert them back](#from-the-mod-to-the-game-without-it), but
   your characters then lose [their weapon specs and weapon expertise](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/WEAPON-SPECS.md).

## Contents

- **Start:** [Windows](#on-windows) · [Linux](#installing-on-linux) · [the Obsidian Edition
  mod](#with-the-obsidian-edition-mod) · [update to a new version](#updating) · [what you need](#what-you-need)
- **Play:** [the wide map](#the-wide-map) · [the window](#the-window) · [mouse, keys and speed](#mouse-keys-and-speed) ·
  [controllers](#with-a-controller) · [sound and music](#sound) · [take a party to Wake of the
  Ravager](#taking-a-party-to-wake-of-the-ravager)
- **Saves:** [saving and loading](#saving-and-loading) · [where your saves are](#where-your-saves-are) · [switching between
  DOSBox, this program and the mod](#switching-engines-or-the-mod)
- **When something goes wrong:** [problems and answers](#when-something-goes-wrong) · [report a
  problem](#reporting-a-problem) · [where the logs are](#where-the-logs-are) · [what is not there yet](#what-is-not-there-yet)
- **More detail:** [the first build](#the-first-start-building-the-game) · [the game selection window](#the-picker) ·
  [starting without it](#starting-without-the-picker) · [the sequel's CD](#wake-of-the-ravagers-cd) · [the mod and its
  updates](#the-obsidian-edition-mod)

Two other guides: [translating the games](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md) and
[how the program works](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md).

## Quick start

### On Windows

Five steps. The pictures show Windows 11. On Windows 10 the same windows look a little different.

**1. Install the games.** Install *Dark Sun: Shattered Lands* and *Wake of the Ravager* from GOG, as you would to play them
in DOSBox. The Obsidian Edition needs **both**. Without the mod, one is enough. Then make [your
backup](#before-you-play).

**2. Download the program.** Get `darksun-recompiled-windows-x64.zip` from the
[latest release](https://github.com/daaki85/darksun-recompiled/releases/latest).

**3. Unzip it.** Right-click the zip and choose **Extract All...**.

![Windows Explorer's Downloads folder with darksun-recompiled-windows-x64.zip right-clicked: the menu's Extract All... item](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/1-extract-all.png)

Type `C:\Games` as the folder and click **Extract**. Any folder you can write to will do, but not
`C:\Program Files`: the program keeps the games it builds beside itself.

![The Extract Compressed (Zipped) Folders window with C:\Games typed as the folder, and its Extract button](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/2-extract-to.png)

**4. Start it.** Open `C:\Games\darksun-recompiled` and double-click `dsun` (`dsun.exe`).

![Explorer in C:\Games\darksun-recompiled, with the application dsun selected](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/3-dsun.png)

The first time, Windows may say **Windows protected your PC**, because the program is not signed by a
known publisher. That is not a virus warning. Click **More info**, then
**Run anyway**.

![SmartScreen's blue "Windows protected your PC" window, with its More info link](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/4-protected.png)

![The same window after More info: the app dsun.exe, Unknown publisher, and the Run anyway and Don't run buttons](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/5-run-anyway.png)

(If an antivirus program names a *threat*, that is something else. Don't override it, and [report it](#reporting-a-problem)
with the release's version, the antivirus program and the alert's exact name.)

**5. Choose a game.** Click a game in the window that opens, the **picker**. Under **Obsidian Edition** you play it with the
mod. Under **Without the mod** you play it as GOG ships it.

![The picker with both games found, none built yet: 1 Build Shattered Lands and 2 Build Wake of the Ravager, marked OBSIDIAN EDITION, "The whole mod: kits, outfits, shadows, dust"; 3 and 4 the games without the mod; 5 Obsidian Loader and 6 SSI transfer under Transfer a party](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/13-mod-picker.png)

The program first builds the game from your copy. Click **Build it**. The first build takes a few minutes, and then the game
starts by itself. Next time it starts at once. Some updates need another build.

![The build question for Shattered Lands without the mod, with Not now, Build both and Build it](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/7-build-it.png)

![The build window: its meter, the step it is on and the time so far](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/8-building.png)

**A game says *Not found yet*?** Click its button, then **Pick folder**, and choose its folder, the one with `DSUN.EXE` in it. The
program remembers it. Then click the game again. If you only downloaded the game, click **Pick installer** instead
([Playing without installing the games](#playing-without-installing-the-games)). A game marked OBSIDIAN EDITION needs [both
games](#the-obsidian-edition-needs-both-games), so it also says when the other one is missing.

![The picker with only Shattered Lands found: with the mod it Needs Wake of the Ravager too, which isn't found yet, and Wake of the Ravager's two buttons say Not found yet: click to show where Wake of the Ravager is](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/9-not-found.png)

![The box that a game that isn't found opens: This game isn't found yet, with the buttons Back, Pick installer and Pick folder](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/16-pick-installer.png)

![The Browse For Folder window that Pick folder opens: Where is Dark Sun installed? Pick the game folder with DSUN.EXE in it](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/10-folder-window.png)

### Playing without installing the games

The program can take a game's files out of GOG's installer without running it. That needs no administrator access.

1. On [GOG's site](https://www.gog.com/account), download the game's offline installer. Its name starts with `setup_dark_sun`.
2. In the picker, click the game that says *Not found yet*, then **Pick installer**, and choose that file.
3. Choose where the game should go, in a folder you can write to. It gets a new folder there, such as `Dark Sun Shattered Lands`,
   and your saves will be in it.
4. For the Obsidian Edition, do the same for the other game. Then click a game to play it.

You can delete the installer afterwards. If the program can't open it, install the game the usual way instead.

### With the Obsidian Edition mod

The mod comes with the program. Follow the steps above and, at step 5, click a game marked **OBSIDIAN EDITION**. There is
nothing else to install. The mod's launcher, the **Loader**, opens first and makes the game's files ready, which can take a minute. Its
window stays open beside the game.

Start a new game to see everything the mod adds. An old save loads, but it lacks some of it.

### Updating

1. Close the game, the Loader and the old version.
2. [Back up both games](#before-you-play).
3. Unzip the new version into a new, empty folder, not over the old one: `C:\Games\Recompiled-0.3.7`, for example. Leave your
   old folders where they are. To keep your window, music and controller settings, copy `dsun.ini` from the old program's folder too.
4. Start the new `dsun` and click a game marked **OBSIDIAN EDITION**. If it finds an older copy of the mod, it asks which to
   play. **New version** copies your options, Journal, named saves and the maps you made first.
5. If it doesn't ask, it didn't find the old folder. Follow the mod's [upgrade
   checklist](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#updating)
   before you delete that folder.
6. Load a familiar save before you delete anything old.

The saves in the game's save window are not copied. They stay [where they are](#where-your-saves-are), and the new version
reads them there. **Named saves** are the extra copies you keep in the mod's Loader.

![An example of the question, from an update to 3.0.0: Bring your things into 3.0.0, with the buttons Back, Old version and New version](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/15-old-version.png)

[Bringing your files from an older version](#bringing-your-files-from-an-older-version) has the special cases. The mod's
3.0.0 and later need 0.3.0 or later of this program, so update both together.

### On Linux

See [Installing on Linux](#installing-on-linux).

## What it is

*Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager*
(1994) are DOS games. GOG ships them with DOSBox, which runs a whole PC in
software and runs the game's code on it instruction by instruction.

Dark Sun Recompiled translates the game's code into a program for your
computer. It emulates only what the game needs around it: DOS, the BIOS, the
VGA, the timer, the mouse and the sound card. The rules and the dice are still
the game's. One program, `dsun`, runs both games, but neither game is included.
It builds each game from your GOG installation's `DSUN.EXE` the first time you start it
([The first start](#the-first-start-building-the-game)), and reads the
game's data files from your GOG installation as you play.

## What you need

- **The games from GOG**: *Dark Sun: Shattered Lands* and/or *Dark Sun:
  Wake of the Ravager*, installed or [only downloaded](#playing-without-installing-the-games). With the Obsidian Edition you need both, whichever one you play
  ([below](#the-obsidian-edition-needs-both-games)). The program contains none of the games' code or data. If you unpacked
  GOG's installer with `innoextract` yourself, first copy what is in the game folder's `__support/save` into
  the game folder itself: without those starting files [the game quits as it
  starts](#when-something-goes-wrong). Each game is recognised by the size of
  its `DSUN.EXE` (611,408 bytes for Shattered Lands, 634,416 for Wake of the
  Ravager, GOG's versions).
- **Windows 10 or 11, 64-bit**, or an x86-64 Linux (what Linux needs is
  [below](#installing-on-linux)). There is no macOS
  build.
- A mouse, or [a game controller](#with-a-controller). The games are played with the mouse and a few keys.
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
- `obsidian-edition`, [the mod](#the-obsidian-edition-that-comes-with-it);
- `recomplauncher.json`, which tells RecompLauncher how to start the games;
- this guide, the README and the licences of the libraries used.

The games it builds go into a `build` folder beside `dsun.exe`. The game folders it finds, or you show it, are remembered in
`dsun.ini` beside the program.

## Installing on Linux

You need an x86-64 Linux, and your copies of the games, installed or [only
downloaded](#playing-without-installing-the-games). [Back them up](#before-you-play) first. There are two
downloads on the [latest release](https://github.com/daaki85/darksun-recompiled/releases/latest)'s page:

- **`darksun-recompiled-linux-x64.tar.gz`**, if you start the program yourself.
- **`darksun-recompiled-linux-x64.AppImage`**, the same folder packed for RecompLauncher.

Both hold everything the program needs, the mod with its Python among it. You need no administrator access and no network, and
on a Steam Deck no change to its read-only system partition.

### From the .tar.gz

Extract the whole archive into a folder you can write to, and start the program from the terminal:

```sh
cd ~
tar -xzf ~/Downloads/darksun-recompiled-linux-x64.tar.gz
cd darksun-recompiled
./dsun
```

Then go on with [step 5 of the Quick start](#on-windows): choose a game and click **Build it**. To update, follow
[Updating](#updating).

**A game isn't found?** It may be in another Steam library, or in a Heroic folder you chose. Click the game, then **Pick folder**, choose its folder
(the one with `DSUN.EXE`), then click the game again. The folder window comes from zenity or kdialog. If you have neither, nothing opens.
Then write the folders into a file named `dsun.ini` beside `dsun`, one line for each game and no quotes, and start the
program again:

```
ds1=/path/to/Shattered Lands
ds2=/path/to/Wake of the Ravager
```

**To start a game without the picker:**

- with the mod: `./dsun --obsidian --game="/path/to/Shattered Lands"`
- without it: `./dsun --game="/path/to/Shattered Lands"`

### With RecompLauncher

RecompLauncher installs the AppImage itself. Its Easy Setup asks for each game's folder, the one with `DSUN.EXE`, and builds that game.
A tile with the Obsidian Edition asks for both games' folders. Each game has two tiles, one with the mod and one without. After the setup a
tile goes straight into the game.

RecompLauncher keeps the settings, the builds, the log and the saves in a separate data folder, so [your saves are in another
place](#where-your-saves-are).

### Starting the AppImage yourself

Unpack it first. The program writes the games it builds beside itself, and can't do that in an AppImage that isn't unpacked:

```sh
chmod +x ~/Downloads/darksun-recompiled-linux-x64.AppImage
~/Downloads/darksun-recompiled-linux-x64.AppImage --appimage-extract
./squashfs-root/AppRun
```

Where this guide has `./dsun`, type `./squashfs-root/AppRun` instead.

### If a message asks for Python

The downloads bring Python 3 with them. If a message still asks for it, or for tkinter, unpack the download again, whole. If that doesn't help,
install both: `sudo apt install python3 python3-tk` on Ubuntu, `sudo dnf install python3 python3-tkinter` on Fedora. Set
`PYTHON` to choose another Python. `python3 -m tkinter` checks that it can open a window.

You can also [build the program from source](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md). For version 0.2.7 or
earlier, follow the `PLAYING.md` inside that download.

## The first start: building the game

The program you download holds only this project's code. Nothing of the
games is in it. Each game's code is made on your computer, from your copy, the
first time you start that game:

1. A box asks whether to build the game from your copy. Click **Build it**, or **Not now** to stop. If the other game is installed too,
   **Build both** builds one after the other. Then you choose what to play, in the picker or, with the Obsidian Edition, in its Loader. With
   the keyboard, Left and Right move the gold outline and arrow, and Return presses the button they mark.
2. A window shows the builder's steps: it reads the game's `DSUN.EXE`,
   finds its routines, translates them to C, translates the sound drivers,
   and compiles the result with GCC, which comes with the program.
   If GCC fails, the builder tries TinyCC. That takes only seconds, but the game then runs at about a third of the speed. On a slow PC that
   can be slower than in DOSBox.
   The window shows how far the build is, the step it is on, the time so far and, once it can tell, a rough time left. As long as the
   meter moves, it is still working. The mod's Loader shows the same in its status line. Escape hides the window, but the build
   goes on, and the game comes up when it is done.
3. The game starts. Next time it starts at once, until an update needs [another build](#when-it-builds-again).

![The build question for Shattered Lands with the Obsidian Edition: Not now, Build both and Build it on stone buttons, Build it marked with the gold outline and arrow as the one Return presses](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/build-question-hover.png)

![The mouse is over row 1. The gold arrow marks row 3, which Return selects.](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/picker-hover.png)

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

### When it builds again

The program asks to build a game again after some updates: of the mod, if its helper is new, or of this program, if it
needs newer game code. The program also asks when the
`DSUN.EXE` of a game without the mod has changed. To build a game again yourself, press **Rebuild** in the picker, or start `dsun --rebuild` once (for a game
without the mod). Both ask first. Don't delete the folder you installed the game in: your saves can be there.

**If a build fails** or you stop it, the game you had stays as it was, and a message tells you why. For more, look in `build.log` in the game's
folder in `build`.

## Starting a game

### The picker

The **picker** is the window where you choose a game. It opens when you start the program with no option. Choose your game: under **Obsidian Edition**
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
transfer** (SSI's utility, for a party from the original game); without the mod, **SSI
transfer** alone (see [Taking a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager)).

When a newer version of the program is out, a line at the foot tells you. **Open its page** (or N) opens the download page in
your browser; the program downloads and changes nothing itself. It asks GitHub for the newest version's number each time the
picker opens, and sends nothing about you. With no internet there is no line, and no start waits for one. **Stop telling
me** stops the program from asking GitHub and showing the line. The mod's Loader stops too, when you open it from this program. To have them back, delete the
line `newversion=0` from `dsun.ini`. RecompLauncher brings new versions itself, so the program doesn't look for one when RecompLauncher starts it, or when you
start it with `--data`.

A button that can't start yet stays in the list and says why:
- *Not found yet*: click it, then **Pick folder**, and show the program the game's GOG folder (the one with
  DSUN.EXE), or **Pick installer** for a game you [only downloaded](#playing-without-installing-the-games). The folder is remembered, and the picker comes back with the game found: click it again.
- *The mod's folder not found*: the `obsidian-edition` folder that comes with the program is missing. Unzip the release
  again, whole. To play a copy that you downloaded separately, see [Installing the mod yourself](#installing-the-mod-yourself).

  ![The picker with no mod found. Rows 1 and 2 say that the mod's folder was not found, and rows 3 and 4 are the games as GOG ships them](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/6-picker.png)

- *Needs Wake of the Ravager too, which isn't found yet* (or *Shattered Lands*): the mod needs both games. Click
  the button and choose the missing game's folder.

The OBSIDIAN EDITION buttons hand the start to the mod's Loader, which prepares the mod's files and
starts the game on this program with the options saved in its Options tab (kits, the mod's rules,
outfits and shadows on the map, dust, scrolling with the middle button and the dice log, unless you
switched some off); the Loader's window opens beside the game, as it does in DOSBox. The game
window's title then ends in *(Obsidian Edition)*. The first start of each game with the mod builds
the mod's game first, and so does the first after a mod update that changes its helper (or a Loader
choice that changes the patched game, [below](#the-obsidian-edition-mod)).

#### The Obsidian Edition needs both games

The Obsidian Edition starts only with both games on the computer, whichever one you play, because it
takes pictures from the files of both. GOG and Steam sell the two together, so you probably have both already:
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
marked *Not found yet* on the picker. Click its button and a window asks for its folder, or for [GOG's installer](#playing-without-installing-the-games). The folder is then remembered.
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

The program writes a log of what it does ([where it is](#where-the-logs-are)). `log=full` in `dsun.ini` (or the environment variable `DS_LOG=full`) keeps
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

Both games show their map in a 16:9 window, with the game's controls at their usual size in the middle. For the original 4:3 picture, set
`DS_WIDE=0`, or switch off **Wide view** in the mod's Loader.

- **Zoom** with the mouse wheel while you walk or fight: forward to come closer, back to see more. There are five steps, 2, 2.5, 3, 4 and 5
  times the size of the game's dots on a screen 1080 dots high. You start at 3, and at 5 you see little more than in the original. The controls and
  the combat log keep their size. While a window is open the wheel does nothing, and over the combat log it scrolls the log.
- **Scroll** by putting the pointer at the window's edge, or hold the wheel down and drag. The map glides. `DS_WIDE_GLIDE=0` moves it in the
  small steps of the original instead.
- **The map stays where you put it**, also when the party walks out of the picture or somebody acts out of sight. **H** brings it to the leader.
- **Night, dusk, rooms, torches and lanterns** are lit in full color with the Obsidian Edition, and a flame's light fades out softly.
  `DS_WIDE_LIGHT=0` keeps to the original 256 colors, as in DOSBox.
- **Every light reaches as far as the *Player's Handbook* says**, with the Obsidian Edition: a torch 3 squares, a lantern 6, continual light 12.
  At night a target in that light, friend or foe, is hit without the penalty for the dark. `DS_WIDE_GLOW=0` keeps the lights as in DOSBox,
  and so does `DS_WIDE_LIGHT=0`.
- **Shadows, dust and hidden figures** are soft, with the Obsidian Edition: a shadow is a darker shade of the ground it falls on, a puff of dust is a
  cloud and not a pattern of dots. `DS_WIDE_SOFT=0` draws them in the original 256 colors, and so does `DS_WIDE_LIGHT=0`.
- **The party in Wake of the Ravager** has the same colors as in Shattered Lands, with the Obsidian Edition. `DS_WIDE_OWN=0` shows the closest
  match among the sequel's 256 colors instead.
- **Wake of the Ravager's map** is lighter and a little warmer with the Obsidian Edition, closer to Shattered Lands. People and creatures keep
  their colors. `DS_WIDE_LIFT=0` leaves the map as dark as in DOSBox, and so does `DS_WIDE_LIGHT=0`.
- **Magic items** shine in more than the game's 256 colors, with the Obsidian Edition: a glint runs along a weapon, a shield or armor, and
  the color of a named item flickers, ripples, swells or sparks. `DS_WIDE_SHINE=0` keeps the original shine.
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

The inventory, shops and conversations have wide layouts. With the mod, making a character has one too, and its **SPELLS**,
**PSIONICS** and **WEAPONS** buttons open the game's windows before you click DONE. Every other window shows at its usual size over the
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

- **FPS** is how many pictures the window shows a second, up to as many as your screen can show. If it is low, your computer can't keep up or is saving
  power.
- **Game** is how many new pictures the game made in that second. That is up to about 70 while the party walks, and few when little moves.

They are off at first. The program remembers your choice in `dsun.ini` (`fps=1`). If `DS_FPS=0|1` is set, that decides instead. The Loader's
**Show FPS** box decides until you press F12. After that your F12 choice holds, until you click the box again.

### Mouse, keys and speed

- **The pointer** is the one from the game. Over the title bar, the window's edges and any black bars you see your desktop's pointer instead. The right
  button opens the games' small menus. On the list of characters, for example, a right click on a place gives NEW, ADD and CANCEL. In a shop,
  the thing under the pointer shows its name.
- **The keys** are those in the games' manuals, such as Escape for the menu and E for Effects. **A** or **F6** stops the animations and starts
  them again. With the mod, A walks to the left outside a fight, so press F6 there. The keys also stop the [people and creatures who move while they
  stand](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#figures-that-move-while-they-stand).
  On a controller, A is a click instead. Hold **Shift** as Wake of the Ravager starts to skip its intro.
- **The game's speed** is the original's, however fast your computer is.

### The pages that the mod adds

The Obsidian Edition adds the Journal, a world map to travel by, a page of the keys and the Merchants' Calendar. You open them from the game
menu (Escape), or with a key on the map: **J** the Journal, **O** the world map, **K** the keys and **C** the calendar. Outside a fight a click on
the date in the combat log opens the calendar too. The game waits while you read. **Done**, Escape or the page's key closes it. [Playing with the
mod](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md) tells how each
works. They need the mod's 3.0.0 or later, started through its Loader.

### With a controller

You can play both games, with the Obsidian Edition or without, with a game controller: Xbox, PlayStation
and most others, and the built-in one of a handheld such as the ROG Ally or the Steam Deck. Plug it in before or while you play. There
is nothing to switch on. The mouse and the keys go on working beside it. The names below are an Xbox controller's.
With the mod, the game lists the buttons too while a controller is
connected: press Start, then choose **Keys**. The D-pad or the right stick turns its pages, and B closes it.

"In a window" means the games' windows, such as the inventory or a shop. The picker and [the pages that
the mod adds](#the-pages-that-the-mod-adds) are below the tables. A dash means that you don't need the button there.

| Control | On the map | In a fight | In a window |
|---|---|---|---|
| Left stick | moves the pointer | moves the pointer | moves the pointer |
| D-pad | walks, a step at a time or held | moves the pointer a little | moves the pointer a little |
| A | left click: walk there, talk, press a button | left click | left click |
| B | Escape | Escape | closes the window |
| X | right click: the next pointer | right click: the next pointer | right click |
| Y | inventory | attacks the enemy picked (with the mod) | - |
| LB | the leader before | the enemy before | - |
| RB | the leader after | the enemy after | - |
| LT held | shows what can be used (with the mod); A on a name acts on that thing | shows what can be used (with the mod); A on a name acts on that thing | - |
| Right stick | scrolls the map | scrolls the map | turns a page's list |
| Left stick pressed | zoom out | zoom out | - |
| Right stick pressed | zoom in | zoom in | - |
| Start | the game menu | the game menu | - |
| Back | the area map | the area map | - |

Hold **RT** and press another button for the things you need less often:

| Control | On the map or in a window | In a fight |
|---|---|---|
| RT + A | answers yes (Y) | answers yes (Y) |
| RT + B | answers no (N) | answers no (N) |
| RT + X | take all, while looting | guard |
| RT + Y | sell plain gear, in a shop | wait |
| RT + LB | quick save (without the mod, the save window) | take the move back |
| RT + RB | the load window | the end of move menu |
| RT + D-pad up | cast a spell or use a psionic power | cast a spell or use a psionic power |
| RT + D-pad right | the Journal (without the mod, the spells) | the Journal (without the mod, the spells) |
| RT + D-pad left | the character sheet | the character sheet |
| RT + D-pad down | the combat log (without the mod, Effects) | the combat log (without the mod, Effects) |
| RT + left stick pressed | the frames a second, on or off | the frames a second, on or off |
| RT + Start | Enter | Enter |
| RT + Back | Space | Space (takes the party off computer control) |

In the program's windows (the picker, the question before the first build) the D-pad moves between the buttons, A
presses the lit one, and B goes back. Names still need a keyboard: when you make a character, you can keep
the name that the game suggests.

On [the pages that the mod adds](#the-pages-that-the-mod-adds) (the Journal, the world map, the calendar, Keys) the D-pad does what the arrow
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
saved here loads in DOSBox and the other way round. But DOSBox may read [another copy of the slot](#where-your-saves-are).

With `--data <folder>` or `RECOMPLAUNCHER_DATA` (how RecompLauncher starts the program), saves and
rosters are kept in `<data>/saves/shatteredlands` or `<data>/saves/wakeofravager` instead, and the
game's folder is left untouched. What the game writes goes to the saves folder. If the saves folder
doesn't have a save, the program reads the one in the game folder. It never deletes or renames the copy in the
game folder (the games' save windows have no button for either). If the game ever does delete or rename such a
save, a small file such as `SAVE01.SAV.deleted` in the saves folder keeps the copy in the game folder out of the
game's list. Delete that small file to see the save again. If the program can't write in the saves folder, it shows a message and doesn't start
the game. The files kept in the saves folder are
`SAVE01.SAV` to `SAVE10.SAV` (and the mod's `SAVB`, `SAVC`, `SAVD` and `SAVQ` pages),
`CHARSAVE.GFF`, `DARKSAVE.GFF` and `DARKRUN.GFF`. The Obsidian Edition's saves are in
[separate folders](#the-obsidian-edition-that-comes-with-it).

**Your older save is safe while the game writes a new one.** The new one takes its place only when it is whole, so a full disk, a crash or a
power cut doesn't harm it. You may then find a file ending in `.new`, which you can delete. If a cloud drive has put another save in the slot
meanwhile, that one is kept as `SAVE01.SAV.other`.

**If a save can't be written**, a message tells you, even while you are closing the game. Make room on the disk, unlock a read-only file or
close the program that uses it, and choose **Try again**. **Give up** goes on without that save.

**If a save came out damaged**, a message tells you that too. In the original games this can happen after a save that failed, and they
don't notice. Choose **Keep older**, then save once more. If the message comes again, close the game, start it again and load your last save.

Back your saves up now and then all the same: the program is an alpha.

### Where your saves are

A **data folder** is one that you name with `--data`, or that RecompLauncher uses for you. If you never set one up, look at the
rows without it.

| How you start the game | Where to look first | What to back up |
|---|---|---|
| This program, from the picker or with `--game`, with the mod or without | The game's folder. This program doesn't read `cloud_saves` there. | The whole game folder |
| RecompLauncher or `--data`, without the mod | `saves/shatteredlands` or `saves/wakeofravager` in the data folder. A save that isn't there is read from the game's folder. | The data folder and the game folder |
| RecompLauncher or `--data`, with the mod | `saves/shatteredlands-obsidian` or `saves/wakeofravager-obsidian` in the data folder. The mod [copies some saves there](#which-saves-the-mod-uses). | The data folder and the game folder |
| *Shattered Lands* in DOSBox or DOSBox-X, with the mod or without | `cloud_saves` in the game's folder. A save that isn't there is read from the game's folder itself. | The whole game folder, `cloud_saves` with it |
| *Wake of the Ravager* from GOG's shortcut | `cloud_saves` in the game's folder, then the game's folder itself. | The whole game folder, `cloud_saves` with it |
| *Wake of the Ravager* from the mod's Loader | The game's folder. | The whole game folder, `cloud_saves` with it |

**A slot looks empty, or older than you remember?** Don't save over it.

1. Close the game.
2. Find the same file, `SAVE01.SAV` for the first slot, in the other folder of the table. Compare the dates.
3. Copy the newer one into the folder your program reads first. Keep a copy of any file it replaces.

### Switching engines or the mod

The same save files load in this program and in DOSBox. Whether you find them depends on the folder, and whether the game can
read them depends on the mod. [Back up both games](#before-you-play) before each of these changes.

#### Between DOSBox and this program

A slot can hold two saves, one in `cloud_saves` and one in the game's folder. DOSBox shows you the first and this program the
second. So before you save, load the slot and check that it is your newest game. If not, follow the three steps above.

#### From the mod to the game without it

- **Shattered Lands**: the game without the mod reads only page 1 of the save window (`SAVE01.SAV` to `SAVE10.SAV`), and no
  save that holds any of the mod's items. The mod's other pages (`SAVB`, `SAVC`, `SAVD`, and QUICK's `SAVQ`) need the mod.
- **Wake of the Ravager**: each start with the mod converts the sequel's roster and saves to wider character
  sheets, which the game without the mod can't read. Keep starting it with the mod, or [convert them back with the
  Loader](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RAVAGER.md#your-sequel-saves-are-converted).
  Do that **before you delete the mod**. If you convert them back, your characters lose their weapon specs and weapon expertise.

## Sound

The game sounds as it would with an AdLib and a Sound Blaster card. Music plays
through the game's AdLib driver on an emulated OPL3 chip. Speech and effects
play through an emulated Sound Blaster. *Wake of the Ravager*'s music is CD audio,
played from GOG's OGG files. The program ignores the game's `SOUND.CFG`.
*Shattered Lands*' music comes from the first of these that is usable:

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
   `CM32L_CONTROL.ROM` and `CM32L_PCM.ROM`) in a folder of your choice.
2. Add a line to `dsun.ini` beside the program: `mt32roms=C:\path\to\the\folder`.
3. Start the program. If the ROMs work, the `[mt32]` line in the log confirms it and the
   music comes from the MT-32. The program still never reads the game's `SOUND.CFG`.

Without the line, or with the files missing, the music is the next in the
[order above](#sound): the GUS patches when they are given, else the FM music.

### Gravis UltraSound music

Shattered Lands also came with music for the Gravis UltraSound card. It is General MIDI
music, played with the card's instrument files ("patches") by Gravis's UltraMID program. This
program does the work of the card and of UltraMID, and plays that music from GUS
patch files (`.pat`) that you supply. None are included. Either kind works:

- **The patches that came with the card**, in the `MIDI` folder of an UltraSound install
  (`ULTRASND\MIDI`, with `acpiano.pat` and the rest). The instruments are
  found by the game's UltraMID map (`UM206A.INI`, `UM206.INI` or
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

- **A party from the Obsidian Edition**: use the
  picker's **Obsidian Loader**, under *Transfer a party* and marked OBSIDIAN EDITION. It keeps the mod's
  items, your kits and the weapons you chose, and needs Obsidian Edition 2.21.6 or later. It does the same as **Take the party to Wake of the Ravager...** in the mod's Loader. The Loader asks
  which *Shattered Lands* save to use. If the sequel's roster already has characters of the same names, it asks
  whether to replace them. It puts the party into that roster with the mod's items, kits, chosen weapons,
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

Each release carries the Obsidian Edition it was made for, in the `obsidian-edition` folder beside the
program, and a Python that runs its Loader: the picker's OBSIDIAN EDITION buttons work at once, with
nothing else to install. It is a separate program under another license (GPL 3, the folder's `LICENSE`).

**The version you played last starts again**, from the picker or with `--obsidian`. The program asks before another one
takes its place:

- **A newer one is there**, as after an update. The first OBSIDIAN EDITION button you press asks which to play, **New
  version** or **Old version**.
- **You have the same version in another folder too**, with a Journal or saves in it. It asks once: **Copy** brings them
  over, and **Other one** plays the version in that folder from then on. If you have played the mod that came with the program both
  with a data folder and without one, it asks about that too, because each keeps a separate Journal and named saves.
- **The one you played last isn't there**, for example because its drive is off. A message tells you once. **Start anyway** plays without your
  files, and the program asks about them when the folder is back, even if you have played another old version meanwhile. If you moved the
  whole games folder, the message names the folder it found in the new place, and **Start anyway** goes on with that one.

**Where it looks for an older one.** The folder can have any name. It can be in the program's folder, beside it, or beside the folder that holds
it: `C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.7`, for example, if the program is in
`C:\Games\Recompiled-0.3.7\darksun-recompiled`. The program also finds three others: a copy of the mod that you unzipped the program into, a copy
that came with an earlier release of the program, and a copy that `dsun.ini` names.

**If you have a newer version of the mod** in one of these places, that one is played instead of the program's. To go back to the program's, move
the newer one away. Your files stay in the newer one, because nothing is copied from a newer version to an older one. A mod that came with a newer release of
this program doesn't count, since it was made for that release.

#### Bringing your files from an older version

**New version** first copies what is yours from the old folder: the Loader's settings, both **Named saves** folders, the
**Journal**, `area-test-saves` and the areas you made. From `dos` it takes the lists your saves need: `RAVITEMS.GFF`, and
`sl-area-items.json` and `wotr-area-items.json` for the maps you made. The old folder stays as it is. You are asked until
every file is in the new folder, the same byte for byte, and not again after that. The saves in the game's save window are not
copied, because both versions [read them where they are](#where-your-saves-are).

Most players need nothing more. The special cases:

**Before the copy**

- Close the old version first. While it plays, or one of its files is being written, a message asks you to close it.
- If you have several other versions, a list asks which one is yours. It shows each folder with its version and, if its files tell, when you
  last played it. The program copies or starts only the one you pick, and doesn't ask about the others again. If you picked the wrong one,
  delete `carried-over.txt` in the new folder and start again. The other one's files are then put beside those that are there.
- If the area editor was cut off before you saved a map, that map isn't copied. The question tells you about it. Open the old
  version's area editor once more, and it offers you the map.
- If you were testing a map from the old version's area editor and the test was cut short, the old version starts once more
  first, to put your saves back.

**Two files with one name**

- A file that is already in the new folder is never replaced. If the old folder has a different file of the same name, the old
  file is put beside the new one, with `Older version -` before its name.
- That can happen to your options, if you opened the new version before you brought them over. To use the old ones, close the mod and rename
  them to `settings.json`.
- An area map that is put beside another also gets `.kept` after its name, so that the mod doesn't load both. To use it, take that off and give
  the map another name.
- If the new folder already has named saves, all the named saves from the old folder get `Older version -` before their
  names, because the Loader keeps one copy for each slot.
- Some drives don't allow every file name. The file then gets a similar name: on a memory card, `Before Tyr 12:30.SAV` becomes
  `Before Tyr 12_30.SAV`.

**A file can't be copied**

- If a file can't be copied, for example because the disk is full, the old version starts this time, and the next start asks again. The same
  happens after a power cut during the copy. On a memory card or a network drive you may then find files ending in `.tmp`, which you can delete
  once everything is copied.
- If some of your files are on a drive that isn't connected, or in a folder your account can't read, a message tells you.
  **Start anyway** copies the rest and plays without them, and the next start asks again. If the drive is gone for good,
  remove the link to it from the old folder.

**Afterwards**

- If you go back to the old version for a while and then return to the new one, everything new in it is copied too. Only the Journal's new
  entries stay apart. They go into a file beside the new Journal, `Older version - journal.jsonl`, and don't show in the game. The
  two can't be joined, because both number their entries and your saves hold the numbers.
- What isn't copied either: the old version's crash reports, its logs, and any of the program's files that you changed.

#### Staying with the old version

**Old version** starts the one you had, now and next time. The picker shows its version if it is older than the one that came with the program. The program asks
again when a newer release comes. To be asked sooner, delete the `oldmod=` line in `dsun.ini`. What you have played in the old one since is then
copied too. Don't delete the lines `mod=`, `mod2=` and so on, because they may be the only record of where your files are.

#### Which saves the mod uses

Without a data folder both versions use the same saves, in the game's folder. A game saved in the newer one may not load in the older.
For *Wake of the Ravager* the Loader also copies a save from `cloud_saves` into a slot that is empty in the game's folder.

With `--data` or `RECOMPLAUNCHER_DATA` (as RecompLauncher starts the program) the mod runs from a copy in
`obsidian-edition` under the data folder. An update of the program brings that copy up to date and keeps
what is yours in it: the Loader's settings, named saves, the Journal and the areas you made. If the mod has a new area with the same
name as one of yours, yours becomes `Older version - NAME.json.kept`. If one of the mod's files is missing
from the copy, or one of the Loader's program files is cut short, the program puts it back at the next start. The mod's saves are in
`saves/shatteredlands-obsidian` and `saves/wakeofravager-obsidian`, apart from the unmodded games'. A save that
only your game folder has, or its `cloud_saves`, is copied there when the mod starts. If both have a save in one
slot, *Shattered Lands* gets the newer, and the Loader names the other. If you save in that slot in the game folder again,
say in DOSBox, the next start copies the new save and keeps the first copy beside it, with
`.BAK` after its name. If you have saved over the copy yourself, nothing is copied. The game folder itself is not changed.

### Installing the mod yourself

You need this only to play a copy of the mod other than the one that came with the program. For most players [the
one that came with it](#with-the-obsidian-edition-mod) is the right one.

1. Install the mod as [its README](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/README.md#running-it-windows)
   says. Extract its zip (for example into `C:\Games`) and start its *Start Obsidian Edition.bat* once. It offers to install Python if you have none.
2. Extract this program's zip **into the mod's folder**, the one with *Start Obsidian Edition.bat*. This is the one case where
   one download goes inside the other. The pictures are of older versions.

   ![Extract All's window with the mod's folder typed in: C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.5](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/11-mod-extract.png)

   ![The mod's folder in Explorer with the new darksun-recompiled folder in it, among the mod's folders (art, docs, dos, dosbox-x, dsloader)](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/12-mod-folder.png)

3. Open that `darksun-recompiled` folder, double-click `dsun`, and click a game marked **OBSIDIAN EDITION**. The mod's Loader opens.
   The first time, click **Build it** and wait a few minutes.

   ![The build window for Shattered Lands marked OBSIDIAN EDITION, showing progress and time remaining](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/14-mod-building.png)

To leave the program where it is, write the mod's folder into `dsun.ini` instead, as `mod=C:\path\to\that\folder`. The picker also finds
the mod's download if you unzip it beside the program or inside its folder.

Two ways to play from then on:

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
  Loader's window opens beside it with its dice log and Options tab.

### The mod's settings and its builds

The Loader's Options tab has a section **Dark Sun Recompiled (from the next start)** for the settings that only this program reads. [The
mod's page on Dark Sun
Recompiled](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#its-switches-on-the-options-tab)
describes each. A setting you change there wins over the same line in `dsun.ini`.

**Some choices need another build.** A choice that changes the game's program, such as **Steady pace**, does. The program keeps two
builds of each game with the mod, so once both settings are built you can switch between them at once. The **Takes effect** column of the mod's
[Options tab at a glance](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/LOADER.md#the-options-tab-at-a-glance)
tells when each of the other choices works. If a switch still seems stuck, the picker's **Rebuild** builds the game again.

**A mod newer than this program** can still be built, but the build may lack a part of the game's code. The game then stops
when it reaches that part, and the next start asks to build it again with the part in it. The message **The game may stop
partway** warns you when that is likely.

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
- **"The build stopped"**: choose **Show the log** and look for the first error in it. Then check these:
  - The program is in a folder you can write to, not in `Program Files`.
  - You can read the game's folder.
  - The `builder` folder is beside `dsun.exe`. If not, unzip the release again, whole.
  - For a copy of the mod that you installed yourself, start the mod once through its Loader.

  If it is none of those, [report it](#reporting-a-problem) with `build.log`.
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
- **The window opens and closes at once**: if the Loader stops as it starts, because it finds no Python
  that can run it, a message tells you. Its **Show the log** button
  opens `loader.log`. The mod's `Start Obsidian Edition.bat` checks
  its Python. Otherwise [report it](#reporting-a-problem) with the logs.
- **The game stops or the screen goes wrong**: start the game again and do what you did. Keep [the
  log](#where-the-logs-are), and [report it](#reporting-a-problem). Lines saying `no function at ...` mean the game
  reached code that has not been translated yet. The next start
  offers to build the game again with it (**Just launch** plays the build you have, and asks again next time).
- **The game freezes** (the window stops answering, or the picture stands still): wait ten
  seconds, because it may only be a slow scene. Then [report it](#reporting-a-problem) with the log. If it has a line with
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
  the game's requests to the mouse driver.
- **The game quits with a message** (such as a file it could
  not find): the window stays, sometimes black, until you press a key. The message is in the log.

### Reporting a problem

Open an issue in the [issue tracker](https://github.com/daaki85/darksun-recompiled/issues). Please tell us:

- the version of this program, and of the mod if you play with it (the Loader's title bar shows it);
- Windows 10, Windows 11 or which Linux;
- which game, with the mod or without, and how you start it;
- what you did, step by step, and what you clicked last;
- what you expected, and what happened instead;
- the log, and a screenshot if something looks wrong.

### Where the logs are

Copy the log before you start the program again. Each start writes a new one. The one before it is kept as `dsun-previous.log`.

| How you start | What to send |
|---|---|
| Windows | `dsun.log` beside `dsun.exe`. If that folder can't be written to, it is `%TEMP%\dsun.log`. |
| Windows, with the mod from the picker | The same, and `dsun-picker.log` and `loader.log` beside `dsun.exe`, and `play.log` in the mod's `obsidian-edition` folder |
| RecompLauncher or `--data` | `dsun.log` in the data folder, and with the mod also `loader.log` there |
| Linux, without a data folder | The program writes to the terminal. To keep it, start it as below. With the mod, `loader.log` beside `dsun` too. |
| The build stopped | `build.log` in the game's folder in `build`. The message's **Show the log** opens it. |
| The game froze or crashed with the mod | The newest zip in the `crash-logs` folder in the mod's folder, if there is one, and the logs above |

```sh
./dsun --game="$HOME/GOG Games/Dark Sun Shattered Lands" 2> log.txt
```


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
