# Playing Dark Sun Recompiled

A how-to for players. It covers what you need, how to install and start the
program, how it behaves while you play, the Obsidian Edition mod, and what
to do when something goes wrong. How the program works inside is in
[DESIGN.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md); where the project stands is in
[STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md).

**Read this first.** The project is an alpha. Only the opening areas of each game have been
played on it ([STATUS.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)
lists them); past them it may stop with an error. Keep your DOSBox installation; your saves work
in both (see [Saving and loading](#saving-and-loading)).

## Quick start

1. Install *Dark Sun: Shattered Lands* and/or *Wake of the Ravager* from
   GOG, as you would to play them in DOSBox.
2. On Linux, follow [Installing on Linux](#installing-on-linux). On Windows, unzip `darksun-recompiled-windows-x64.zip` anywhere you can write to.
3. Start `./dsun` on Linux or double-click `dsun.exe` on Windows. It opens a window with a button for each thing
   it can start: **Shattered Lands** and **Wake of the Ravager** with the
   Obsidian Edition (the buttons marked OBSIDIAN EDITION, at the top), the
   same two games as GOG ships them, and **Transfer a party** when both
   games are installed. Click one, or press its number and Return. A game
   it hasn't found says *Not found yet*: click it and show the program the
   game's GOG folder (the one with DSUN.EXE), once.
4. The first time it starts each game it says it will build it from your
   copy: click **Build it**. A window shows the steps; it takes a few
   minutes, once, and the game starts when it is done.
   See [The first start: building the game](#the-first-start-building-the-game).

**With the Obsidian Edition mod:**

1. Install the mod as its own README says (it needs Python; its *Start
   Obsidian Edition.bat* offers to install it).
2. Unzip `darksun-recompiled-windows-x64.zip` **into the mod's folder**
   (the one with *Start Obsidian Edition.bat*), or next to it.
3. Double-click `dsun.exe` and click a button marked OBSIDIAN EDITION. The
   picker hands the start to the mod's Loader, which prepares the mod's
   files and starts the game on this program with everything switched on:
   kits, the mod's rules, outfits and shadows on the map, dust, scrolling
   with the middle button, the dice log; the Loader's window opens beside
   the game, as it does in DOSBox. The game window's title then ends
   in *(Obsidian Edition)*. *Start Obsidian Edition.bat* still works too:
   its Play buttons use this program when it is in or beside the mod's
   folder. The first start of each game with the mod, and the first after
   each update of the mod, builds the mod's game first: click **Build it**.

Windows may warn that the program is unsigned ("Windows protected your
PC"): click **More info**, then **Run anyway**.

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
  Wake of the Ravager*, installed, or their installers unpacked. The program
  contains none of the games' code or data. Each game is recognised by the size of
  its `DSUN.EXE` (611,408 bytes for Shattered Lands, 634,416 for Wake of the
  Ravager, GOG's versions).
- **Windows 10 or 11, 64-bit**, or a Linux with SDL2. There is no macOS
  build.
- A mouse. The games are played with the mouse and a few keys.
- About 150 MB free beside the program for the games it builds (some 40 MB
  for each game, more for the mod's).

For *Wake of the Ravager* the program unpacks the CD's files from GOG's
`game.gog` by itself the first time, see
[Wake of the Ravager's CD](#wake-of-the-ravagers-cd).

## Installing on Windows

1. Download `darksun-recompiled-windows-x64.zip` and unzip it anywhere, for
   example `C:\Games\DarkSunRecompiled`. It holds:
   - `dsun.exe`, the program, and `SDL2.dll`, which it needs beside it;
   - `builder`, the builder that makes each game from your copy of it the
     first time (see [The first start](#the-first-start-building-the-game));
   - this guide and the licences of the libraries used.

   Unzip it somewhere you can write to (not `C:\Program Files`): the games
   it builds go into a `build` folder beside `dsun.exe`.
2. Double-click `dsun.exe`. It looks for the games where GOG installs them
   (`C:\GOG Games\...`, `...\GOG Galaxy\Games\...`, on drives C to H) and
   starts the one it finds; with more than one thing to start it asks
   which: the games, the mod when its folder is found, the transfer. If it
   finds neither, it opens a folder picker: choose the GOG game folder, the
   one with `DSUN.EXE` in it. The folder is remembered in `dsun.ini` beside
   the program, so the next start needs no asking.

   Other ways, when you want them:
   - Open a command prompt in the unzipped folder and run
     `dsun.exe --game "C:\GOG Games\Dark Sun Shattered Lands"`.
   - Open a command prompt in the unzipped folder and run
     `dsun.exe --game "C:\GOG Games\Dark Sun Shattered Lands" --build-only`
     to build a game without starting it.
   - Make a shortcut to `dsun.exe` and add
     ` --game "C:\GOG Games\Dark Sun Shattered Lands"` to its target, after
     the closing quote of the program's path.
   - Copy (or link) your game folder to `game\ds1` (Shattered Lands) or
     `game\ds2` (Wake of the Ravager) beside `dsun.exe`.
   - Edit `dsun.ini`: one line per game, `ds1=C:\where\it\is` and
     `ds2=...`. Delete the file to be asked again.

## Installing on Linux

Download `darksun-recompiled-linux-x64.tar.gz` (every release since the 0.2.0 alpha) on an x86-64 desktop, or build it from source: [BUILDING.md](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md). The launcher uses SDL2.
The builder uses Python 3 and GCC with the C development headers. The Obsidian Edition also
uses NASM and its Python Loader uses Tkinter. TinyCC is an optional fallback and runs the
game at about a third of GCC's speed.

- Ubuntu 22.04 or newer: `sudo apt install libsdl2-2.0-0 python3 build-essential nasm python3-tk`.
- Fedora: `sudo dnf install 'libSDL2-2.0.so.0()(64bit)' python3 gcc glibc-devel nasm python3-tkinter`.
- Steam Deck Desktop Mode, or any of these desktops without administrator access: use
  the Linux x86-64 [Miniforge installer](https://github.com/conda-forge/miniforge/releases)
  in your home folder. In Konsole, with the default installation location:

  ```sh
  source ~/miniforge3/bin/activate
  conda create -y -n darksun -c conda-forge python=3.12 tk gcc_linux-64 nasm sdl2
  conda activate darksun
  ```

Extract the whole archive into a writable folder and start the picker from the terminal:

```sh
cd ~
tar -xzf ~/Downloads/darksun-recompiled-linux-x64.tar.gz
cd darksun-recompiled
./dsun
```

With Miniforge, activate the environment each time and start with
`LD_LIBRARY_PATH="$CONDA_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ./dsun`
so the launcher can find its SDL2. GCC comes from the activated environment's `CC`.
The first build writes `build/<game>/game.so` beside the launcher. The archive needs
neither FUSE nor changes to the Steam Deck's read-only system partition.

Install your own supported games first. For another Steam library or a custom Heroic
location, pass `./dsun --game "/path/to/folder containing DSUN.EXE"`. For the mod,
extract beside or inside its `obsidian-edition` directory and select an Obsidian button.
The picker starts `python3 -m dsloader launch` in that directory with the selected
game and the absolute path to this launcher. Set `PYTHON` to choose another interpreter.
Run `python3 -m tkinter` to check that it opens a window. The separate `--mod` option
starts the mod's already-prepared files directly; use the picker for the Loader window.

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
   button under the mouse is lit with a double gold edge and the hand
   pointer.
2. A window shows the builder's steps: it reads the game's `DSUN.EXE`,
   finds its routines, translates them to C, translates the sound drivers,
   and compiles the result with GCC (from your environment on Linux, bundled on Windows).
   If GCC fails and TinyCC is available, the builder tries TinyCC. It builds in seconds,
   and the resulting game runs at about a third of GCC's speed. On a slow PC it can be slower than DOSBox.
   The line at the foot of that window moves every second while it works: how far it is in all, the step,
   the files compiled, the time so far and, once it can tell, a rough time left (the window's title, seen
   in the taskbar, says the same). With the Obsidian Edition its Loader's status line says it too, in place
   of "Not connected", until the game starts. A build that seems slow is still working while that line
   moves; a rebuild on the same PC guesses the time left from that PC's last build.
3. The game starts. Next time it starts at once.

![The build question with the Obsidian Edition: Not now, Build both and Build it, each shown lit with its double gold edge as the mouse is over it](img/build-question-hover.png)

![The picker: the two games with the Obsidian Edition and the two as GOG ships them, numbered, the second lit under the mouse](img/picker-hover.png)

The picker says what each button does: **Launch** before a game that is
built and starts at once, **Build** before one that is made first. A built
game has a small **Rebuild** button at its right (or press R with it lit):
the game's next start asks to build it again, and **Just launch** in that
question plays it as it is.

These are the times from starting the builder to finishing the module on GitHub's
Windows machines with the bundled GCC and Obsidian Edition 2.20.3. Your computer and the version
of the mod affect the time: later mod releases have bigger helpers, and since the 0.2.5 alpha the
few giant routines in them are compiled with lighter optimization, which halved a Shattered Lands
build with the mod on a 4-core Linux PC (5:19 to 2:38).

| Build | First build with GCC |
| --- | ---: |
| Shattered Lands | 111–202 s |
| Wake of the Ravager | 120–222 s |
| Shattered Lands with Obsidian Edition | 207–334 s |
| Wake of the Ravager with Obsidian Edition | 158–275 s |
| Character transfer | 37–59 s |

What it makes goes into `build\<game>` beside `dsun.exe` (`ds1`, `ds2`, `ct`
for the party transfer, and `ds1o` and `ds2o` for the Obsidian Edition):
the memory image, the translated code, and `game.dll`, the game's code
compiled. Nothing is downloaded and nothing is sent anywhere. The mod's two
games are built again by themselves when the mod is updated to a new
release of its helper. To build a game again by hand, delete its folder, or
start `dsun.exe --rebuild` once. Each folder's `build.log` says what its
build did.

## Starting a game

`dsun --game <folder>` starts the game in that folder. Without `--game`,
the program looks, for each game, in this order: `game/ds1` or `game/ds2`
beside itself and beside the folder it was started from; the folder
remembered in `dsun.ini` beside the program; GOG's usual install folders
(on Windows `GOG Games`, `GOG Galaxy\Games`, also under `Program Files`, and `Games` on drives C
to H; on Linux `~/GOG Games`, `~/.wine/drive_c/GOG Games`, `~/Games`, `~/.local/share/games`, and
the games under `~/Games/Heroic` and `~/.local/share/Steam/steamapps/common`), in a folder with
GOG's name for the game or GOG Galaxy's (`Dark Sun`, `Dark Sun 2`). With more
than one thing to start it shows its picker (or takes the environment
variable `DS_GAME=ds1` or `ds2`); a game not found is asked for with a folder picker (on Linux,
zenity's or kdialog's, when one is installed) when its button is clicked,
and the folder you choose is remembered.

Each game needs what the builder made for it, `build/ds1` or `build/ds2`
(its memory image and its compiled code), found the same way (beside the
program or the current folder); the program builds it when it is missing.

The program writes a log of what it does. On Windows it is `dsun.log`
beside `dsun.exe`, written on every start (the start before is kept as
`dsun-previous.log`). On Linux it is the standard error; to keep it,
redirect it:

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
folder is the game's drive D: from then on. Nothing to install for it; the
game folder must be writable for that first start. The log says
`unpacking the CD's files from ... (once)` when it does it, and `no .../cd
and no game.gog: the CD's files are missing` when it finds neither. If
the unpacking fails, the game does not start without its CD: a window,
**The CD couldn't be unpacked**, says whether `game.gog` is damaged or the
folder could not be written, and the next start unpacks again.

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
  A left click on the extra map outside the original view walks the party there: it sets off
  towards that edge of the view and, once the view has followed far enough, walks on to the
  spot (a wall or a closed area stops it as in the game). If the party stops short, the click is
  repeated after a second, five times at most. A right click there changes the pointer's mode, as
  on the original view. Inventory, shops and
  conversations have wide layouts of their own, and with the Obsidian Edition so does character
  creation, whose board has SPELLS, PSIONICS and WEAPONS buttons that open the game's own pick
  windows before DONE; every other window (menus, save and load, USE,
  the overhead map, rest, level-up) shows at the interface's size over the darkened map, and the
  title, main menu, character creation without the mod and cut scenes at the same size on their
  own background.
  Set `DS_WIDE=0` to use the original 4:3 display throughout. **F11** or **Alt+Enter** switches to full
  screen and back. Closing the window ends the game at once, without saving.
  The size and full screen are remembered for the next start in `dsun.ini`
  beside the program (`window=960x540`, `fullscreen=0`, `zoom=3`); another line,
  `scale=linear`, smooths the picture instead of the sharp pixels
  (`scale=nearest`, the default). Started from the Obsidian Edition's Loader, the size and full
  screen are the Loader's **Game window** choice instead (16:9 sizes with the wide view), which it
  passes as `DS_WINDOW=WxH` and `DS_FULLSCREEN=0|1`.
- **The mouse** is the game's: the pointer is the game's own pointer, drawn
  by the game (in the wide view, where the game cannot be told where the mouse is, the program
  draws the game's pointer shape there itself). The right button opens the games' pop-up menus (on the
  character roster, a right click on a slot gives NEW / ADD / CANCEL).
- **The keys** are the games' own: Escape for the menus, the games' letter
  shortcuts (such as E for Effects) and so on, as in the manuals. Holding
  **Shift** during the intro of *Wake of the Ravager* skips it, as the game
  itself allows.
- **Speed**: the game runs at the pace of the original's timers (its 18.2 Hz
  clock and the music's 120 Hz timer), not as fast as the computer can.

## Saving and loading

The games save where they always did: `SAVE01.SAV` to `SAVE10.SAV` in the
game folder, with `CHARSAVE.GFF` (the roster of characters). These are the
same files DOSBox writes, so a game saved here loads in DOSBox and the other
way round. Saving in *Shattered Lands* is in its exit menu: Escape opens
"Exit: save game?", SAVE names a slot and writes it, and the game then
exits to DOS, which here closes the program. Load from the title menu's
LOAD SAVED GAME.

Back your saves up now and then. The program is an alpha, and an error
past the tested part of the game could leave a half-written file.

## Sound

Music plays through the game's own translated AdLib driver on an emulated
OPL3 chip, and speech and effects through an emulated Sound Blaster, as the
game would with that hardware. *Wake of the Ravager*'s music is CD audio,
played from GOG's OGG files. There are no sound settings: the game's own
`SOUND.CFG` is ignored and AdLib plus Sound Blaster are chosen (GOG's
Shattered Lands copy selects an MT-32 whose instrument file GOG does not
ship, which is why), unless the program is given an MT-32's ROMs
([MT-32 music](#mt-32-music)) or a Gravis UltraSound's patches
([Gravis UltraSound music](#gravis-ultrasound-music)). A General MIDI
synthesizer or MIDI device on the computer is not used.

Everything is as loud as in GOG's DOSBox (0.74, as GOG sets it up): speech
and effects at the level the game menu's SOUND EFFECT VOLUME bar sets (both
games start it at half, where an effect plays about 21 dB under its
recording; the mod's Loader starts Wake of the Ravager with it full, its
speech as loud as its music), the FM music at DOSBox's level for the chip,
and the CD's music as it was recorded, which no bar changes there or here.

On Linux, ALSA may print a few configuration errors at start when no sound
device is configured; they are harmless.

### MT-32 music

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

Without the line, or with the files missing, the FM music plays as before.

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
  `freepats.cfg` or `ultrasnd.cfg`. The `dir`, `source`, `bank 0`,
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
save. SSI's utility for that, `CHARTRAN.EXE` in the *Wake of the Ravager*
folder, is built into the program too. Start it with both games installed
where the program finds them (see [Starting a game](#starting-a-game)):
when it finds both, its picker offers **Transfer a party** as well. Or from a command prompt:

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
program or by DOSBox is the same file.

## The Obsidian Edition mod

[Obsidian Edition](https://github.com/daaki85/darksun-obsidian-edition) is a
mod for *Shattered Lands* and *Wake of the Ravager*, run through its Loader. It patches the game's
program and adds a resident helper that answers the patched code; the
Loader reads the helper's records to show a dice log and a combat log.

The mod's game is built by this program as well (the patched game and
the helper, translated together, beside the plain game), from the files the
mod's Loader makes from your own copy of the game into the mod's `dos`
folder the first time it starts the game. So, as in the quick start:
install the mod, start it once through its own *Start Obsidian Edition.bat*,
then unzip this program into the mod's folder (or next to it). The first
start of the mod's game on this program builds it (a few minutes), and so
does the first start after you update the mod to a release with a new
helper. Two ways to play from then on:

- **Through the Loader** (*Start Obsidian Edition.bat*): it finds
  `dsun.exe` in or beside its folder and starts that instead of DOSBox,
  with its dice log and window attached as usual, unless an engine is
  chosen in its Options tab's **Engine** section. In a command prompt in
  the mod's folder, `py -3-64 -m dsloader launch --dosbox` goes back to
  DOSBox and `py -3-64 -m dsloader launch --recompiled
  "C:\path\to\dsun.exe"` names a program kept elsewhere.
- **From the program's picker** (`dsun.exe` double-clicked): its buttons
  marked OBSIDIAN EDITION hand the start to the Loader (its `launch`,
  naming this program with `--recompiled`, which wins over the engine
  chosen on the Options tab for that start): the game starts, and the
  Loader's window opens beside it with its dice log and Options tab. The
  picker finds the mod's folder in or beside its own folder (or
  remembered in `dsun.ini` as `mod=`).

In the wide view the Loader also hands the program the mod's own text: the
creation screen's panel on each race, class and kit, the item parchment's
rows, and on the inventory's sheet each member's classes (a priest's in its
sphere's colour) and kits, READ, and a thri-kreen's claw and bite THAC0.

The Loader's Options tab has a **Dark Sun Recompiled (from the next
start)** section for the settings only this program reads, in both games
([the mod's README](https://github.com/daaki85/darksun-obsidian-edition/blob/main/obsidian-edition/README.md#its-switches-on-the-options-tab)
describes each). A switch not left at its default is passed as its
variable: **Wide view** off as `DS_WIDE=0`, **Smooth scrolling** off as
`DS_WIDE_GLIDE=0`, **Map zoom at the start** as `DS_WIDE_ZOOM`, **Wake of
the Ravager's map edge** (20 or 15 times a second) as `DS_RAV_RIM_HZ`,
**MT-32 ROMs** as `DS_MT32_ROMS`, **GUS patches** as `DS_GUS_PATCHES` and
**Full log** as `DS_LOG=full`. A switch left at its default leaves the
choice to `dsun.ini`.

Started without its Loader the mod's game has only its files: the helper's
rules (kits, the creation screen's picks), the shadows, the dust, the
outfits on the map and the middle button's scrolling are all the Loader's
to switch on. `dsun.exe --mod "C:\path\to\obsidian-edition"` starts
it that way, for tests (`DS_RULES=<hex>` sets the rules); so does the
picker with `DS_NO_LOADER=1`.

Each release of this program knows the mod's releases up to its own: with
a newer mod it still builds the mod's game and says so, and the game may
stop where it reaches a routine that build did not find. The next start
asks to build the game again with that routine in it.

The program builds the game the Loader prepared. A Loader choice that
changes the patched game (**Steady pace**, say) needs a build of its own:
the program keeps two builds of each mod game and starts at once when
either matches, else asks to build (**Build it**). So after building both
settings of Steady pace you can switch between them with no further build.
A choice held in the data files alone takes effect at once. If a switch
still seems stuck, the picker's **Rebuild** builds the game again.

**Wake of the Ravager with the mod**: the mod's patched sequel
(`DSUNLOG2.EXE`) and its helper (`DSCLOG2.EXE`) are built the same way
(`build\ds2o`). The Loader starts it on this program when the program has
that build or can make it (its `builder` folder), and DOSBox otherwise; it
prepares the sequel's copies (its widened character sheets included)
before each start, as for DOSBox. The game reads the CD's files from the
same `cd` folder as the plain sequel ([Wake of the Ravager's
CD](#wake-of-the-ravagers-cd)), as drive F: (D: is the mod's folder).

## When something goes wrong

- **"No game found"**: the program did not find a `DSUN.EXE` of a known size
  in the folder it was given, beside itself, in `dsun.ini`, in GOG's usual
  folders, or in the folder you picked. Give the GOG game folder with
  `--game`, or write it into `dsun.ini`. A `DSUN.EXE` of another size
  (another release, or a patched one) is not recognised, and the log
  names the size it saw.
- **"... could not be built"**: the builder stopped. Its window says why,
  and so does `build.log` in the game's folder under `build` beside
  `dsun.exe`. A game folder the program can't read, a `build` folder it
  can't write (unzip the program somewhere other than `Program Files`), or
  a `builder` folder left out of the unzip are the usual causes. For the
  mod's game: start the mod once through its Loader first, so its `dos`
  folder is prepared. Report the `build.log` if it is none of those.
- **"... is not built yet, and the builder ... is not beside this program"**:
  the `builder` folder was not unzipped with `dsun.exe`. Unzip the release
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
  install the game again from GOG. *The files couldn't be written*: free
  100 MB on the game folder's disk and make sure the folder can be
  written. Then start the game again; it unpacks again.
- **The window opens and closes at once**: on Windows, send the logs
  beside `dsun.exe`: `dsun.log`, and for the Obsidian Edition from the
  picker also `dsun-picker.log` (the picker's part) and `loader.log` (what
  the Loader's Python said), with `play.log` from the mod's
  `obsidian-edition` folder. A Loader that stops as it starts (no Python
  that can run it) is said in a message with a **Show the log** button
  that opens `loader.log`; the mod's `Start Obsidian Edition.bat` checks
  its Python. On Linux the Loader's words go to `loader.log` beside `dsun`
  too.
- **The game stops or the screen goes wrong**: on Windows the program's
  log is `dsun.log`, written beside `dsun.exe` on every start (on Linux,
  redirect its standard error to a file, see
  [Starting a game](#starting-a-game)). Do what you did again and keep
  that file. Lines saying `no function at ...` mean the game
  reached code that has not been translated yet; the addresses are also
  written to `misses.txt` in the game's build folder, and the next start
  offers to build the game again with them (`dsun.exe --rebuild` does it
  at once; **Just launch** plays the build you have, and asks again next time). Report the log, what you were doing, and which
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
  not find): its text screen stays up until you press a key, and the
  message is in the log too.

## What is not there yet

- Play past the opening areas of either game: untested. Expect errors and
  report them.
- Wake of the Ravager zoomed out to 2.5x or 2x: a still figure's idle movement in the outer map
  can lag a fraction of a second behind the game.
- A CRT look: none. The display settings are four lines in `dsun.ini`
  (see [While you play](#while-you-play)); the window's size and full screen
  are remembered from the last run.
- MT-32 music needs the MT-32's ROMs, which are not free to ship (see
  [Sound](#sound)); without them the music is the games' FM music.
- Party transfer with the Obsidian Edition's additions to a party (its
  own items, kits and weapon specs): the utility is SSI's, and knows the
  original game's items. For a mod party, use the mod Loader's **Take the
  party to Wake of the Ravager...** instead.
