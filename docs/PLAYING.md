# Playing Dark Sun Recompiled

A guide for players. The copy in your download matches the version you have. The one on GitHub may already describe the
next version.

**This is an alpha.** The opening areas of each game have been played through on it. Past them, only some parts have been
tried ([which parts](https://github.com/daaki85/darksun-recompiled/blob/main/docs/STATUS.md#the-games)), so it may stop
with an error. Keep your DOSBox installation.

## Before you play

1. **Copy each installed game's whole folder** somewhere safe. It is the folder with `DSUN.EXE` in it. The copy must include
   the folder `cloud_saves`, if there is one. If you use RecompLauncher or `--data`, copy [your data folder](#where-your-saves-are) too,
   because your saves are in it.
2. **If a slot looks empty, or older than you remember, don't save over it.** This program and DOSBox can read different
   copies of the same slot. [Find the newer copy](#where-your-saves-are) first.
3. **With the Obsidian Edition, *Wake of the Ravager*'s saves are converted** each time you start that game. The game without
   the mod can't read them after that. The mod's Loader can [convert them back](#from-the-mod-to-the-game-without-it), but
   your characters then lose [their weapon specs and weapon expertise](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/WEAPON-SPECS.md).

## Contents

- **Start:** [what you need](#what-you-need) · [Windows](#on-windows) · [Linux](#installing-on-linux) · [the Obsidian Edition
  mod](#with-the-obsidian-edition-mod) · [update to a new version](#updating)
- **Play:** [the wide map](#the-wide-map) · [the window](#the-window) · [mouse, keys and speed](#mouse-keys-and-speed) ·
  [controllers](#with-a-controller) · [take a party to Wake of the Ravager](#taking-a-party-to-wake-of-the-ravager) ·
  [sound and music](#sound)
- **Saves:** [saving and loading](#saving-and-loading) · [where your saves are](#where-your-saves-are) · [switching between
  DOSBox, this program and the mod](#switching-engines-or-the-mod)
- **When something goes wrong:** [problems and answers](#when-something-goes-wrong) · [report a
  problem](#reporting-a-problem) · [where the logs are](#where-the-logs-are) · [what is not there yet](#what-is-not-there-yet)
- **More detail:** [what the program is](#what-it-is) · [what is in the download](#what-is-in-the-windows-download) · [the first
  build](#the-first-start-building-the-game) · [the picker, where you choose a game](#the-picker) · [starting without
  it](#starting-without-the-picker) · [the sequel's CD](#wake-of-the-ravagers-cd) · [the mod and its
  updates](#the-obsidian-edition-mod)

Two other guides: [translating the games](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md) and
[how the program works](https://github.com/daaki85/darksun-recompiled/blob/main/docs/DESIGN.md).

## What you need

- **The game you want to play, from GOG**, installed or [only downloaded](#playing-without-installing-the-games): *Dark Sun: Shattered
  Lands* or *Dark Sun: Wake of the Ravager*. With the Obsidian Edition you need the other one too. [Any copy of that one will
  do](#the-obsidian-edition-needs-both-games): GOG's, Steam's or the original disc's.
- **Windows 10 or 11, 64-bit**, or [Linux on an x86-64 PC](#installing-on-linux). There is no macOS build.
- **A mouse**, or [a game controller](#with-a-controller). The games are played with the mouse and a few keys.
- **Disk space.** Where the program is, about 150 MB for both games and the party transfer. To play both games with the mod too, you need
  at least as much again. *Wake of the Ravager*'s folder needs another 100 MB, because [its CD is unpacked there](#wake-of-the-ravagers-cd).

## Quick start

### On Windows

Five steps. (On Linux, follow [Installing on Linux](#installing-on-linux) instead.) The pictures show Windows 11. On Windows 10 the same
windows look a little different.

**1. Install the games.** Install the game you want to play from GOG, as you would to play it in DOSBox. The Obsidian Edition needs
**both** games, but the other one can be [any copy](#the-obsidian-edition-needs-both-games). Without the mod, one is enough. Then make [your
backup](#before-you-play). If you can't or don't want to install them, [GOG's installers are
enough](#playing-without-installing-the-games).

**2. Download the program.** Get `darksun-recompiled-windows-x64.zip` from the
[latest release](https://github.com/daaki85/darksun-recompiled/releases/latest).

**3. Unzip it.** Right-click the zip and choose **Extract All...**.

![Windows Explorer's Downloads folder with darksun-recompiled-windows-x64.zip right-clicked: the menu's Extract All... item](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/1-extract-all.png)

Type `C:\Games` as the folder and click **Extract**. Any folder you can write to will do, but not
`C:\Program Files`: the program keeps the games it builds beside itself.

![The Extract Compressed (Zipped) Folders window with C:\Games typed as the folder, and its Extract button](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/2-extract-to.png)

**4. Start it.** Open `C:\Games\darksun-recompiled` and double-click `dsun` (`dsun.exe`).

![Explorer in C:\Games\darksun-recompiled, with the application dsun selected](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/3-dsun.png)

The first time, Windows may say **Windows protected your PC**, because the program is not signed by a known publisher. That is not
a virus warning. Click **More info**, then **Run anyway**.

![SmartScreen's blue "Windows protected your PC" window, with its More info link](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/4-protected.png)

![The same window after More info: the app dsun.exe, Unknown publisher, and the Run anyway and Don't run buttons](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/5-run-anyway.png)

(If an antivirus program names a *threat*, that is something else. Don't override it, and [report it](#reporting-a-problem)
with the release's version, the antivirus program and the alert's exact name.)

**5. Choose a game.** The window that opens is the **picker**. Choose a game under **Obsidian Edition** for the mod, or under **Without
the mod** for the original game.

![The picker with both games found, none built yet: 1 Build Shattered Lands and 2 Build Wake of the Ravager, marked OBSIDIAN EDITION, "The whole mod: kits, outfits, shadows, dust"; 3 and 4 the games without the mod; 5 Obsidian Loader and 6 SSI transfer under Transfer a party](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/13-mod-picker.png)

Click **Build it** to build the game from your copy. The first build takes a few minutes, and then the game starts by itself. Next
time it starts at once. These pictures are of a game with the mod. Without it, the words **OBSIDIAN EDITION** aren't there.

![The build question for Shattered Lands, marked OBSIDIAN EDITION, with Not now, Build both and Build it](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/build-question-hover.png)

![The build window for Shattered Lands, marked OBSIDIAN EDITION, with its meter and the time left](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/14-mod-building.png)

**A game says *Not found yet*?** Click its button, then **Pick folder**, and choose its folder, the one with `DSUN.EXE` in it. The
program remembers it. Then click the game again. If you only downloaded the game, click **Pick installer** instead
([Playing without installing the games](#playing-without-installing-the-games)). A game marked OBSIDIAN EDITION needs [both
games](#the-obsidian-edition-needs-both-games), and its button tells you when the other one is missing.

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

The mod comes with the program, so there is nothing else to install. Follow the steps above and, at step 5, click a game marked
**OBSIDIAN EDITION**. The mod's **Loader** opens first and makes the game's files ready, which can take a minute. Its window stays open
beside the game, with the dice log and the mod's options.

Start a new game to see everything the mod adds. An old save loads, but it lacks some of it.

### Updating

1. Close the game, the Loader and the old version.
2. [Back up both games](#before-you-play).
3. Unzip the new version into a new, empty folder, not over the old one: `C:\Games\Recompiled-0.3.9`, for example. Leave your
   old folders where they are. Then copy `dsun.ini` from the old program's folder into the new one. It holds your window, music and
   controller settings and the game folders you chose.
4. Start the new `dsun` and click a game marked **OBSIDIAN EDITION**. If it finds an older copy of the mod, it asks which to
   play. **New version** first copies your options, Journal, named saves and the maps you made. **Start fresh** plays the new version
   with nothing copied. If it finds several older copies, [a list comes first](#bringing-your-files-from-an-older-version).
5. If it doesn't ask, it didn't find the old folder. Follow the mod's [upgrade
   checklist](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/SAVES.md#updating)
   before you delete that folder.
6. Load a familiar save before you delete anything old.

The saves in the game's save window are not copied. They stay [where they are](#where-your-saves-are), and the new version
reads them there. **Named saves** are the extra copies you keep in the mod's Loader.

![An example of the question, from an update to 3.0.8: Copy your things into 3.0.8, with the buttons Back, Old version, Start fresh and New version](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/15-old-version.png)

[Bringing your files from an older version](#bringing-your-files-from-an-older-version) has the special cases. If you [installed the mod
yourself](#installing-the-mod-yourself), update it together with the program: the mod's 3.0.0 and later need 0.3.0 or later of this program.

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
install both: `sudo apt install python3 python3-tk` on Ubuntu, `sudo dnf install python3 python3-tkinter` on Fedora. To check that it can
open a window, type `python3 -m tkinter`. If you have more than one Python, set the environment variable `PYTHON` to the one to use.

You can also [build the program from source](https://github.com/daaki85/darksun-recompiled/blob/main/docs/BUILDING.md).

## While you play

### The wide map

Both games show their map in a 16:9 window, with the game's controls at their usual size in the middle.

- **Zoom** with the mouse wheel while you walk or fight: forward to come closer, back to see more. There are five steps: 2, 2.5, 3, 4 and 5
  times the size of the game's dots, on a screen 1080 dots high. You start at 3, and at 5 you see little more than in the original. The controls and
  the combat log keep their size. While a window is open the wheel does nothing, and over the combat log it scrolls the log.
- **Scroll** by putting the pointer at the window's edge, or hold the wheel down and drag.
- **The map stays where you put it**, even when the party walks out of the picture or somebody acts out of sight. **H** brings it back to the leader.
- **Click anywhere on the map** to walk there, up to 80 squares. The party goes round what is in the way, but a closed area stops it, as in the
  original game. A right click changes the pointer.
- **The look pointer** reaches 20 squares, but not through walls. A red ring marks whoever it can't reach. In a fight, or with a spell or a
  shot, the map may scroll to the spot before your click counts.
- **More shades of color**: lava and fires glow, water has depth, cliffs look taller, and sand and stone vary a little. Nothing changes its shape
  or place.

The inventory, shops and conversations have wide layouts, and on a shop's shelf the thing under the pointer shows its name. Every other window
shows at its usual size over the darkened map. The title, the main menu and the scenes of the story are in the middle of the window.

**With the Obsidian Edition** you also get:

- **Light in full color** at night, at dusk and indoors. Each light reaches as far as the *Player's Handbook* says: a torch 3 squares, a lantern 6,
  continual light 12. A target in that light, friend or foe, is hit without the penalty for the dark.
- **Lifelike light**: walls and shut doors stop the light of torches and fires, and people, trees and pillars throw shadows away from it. At night, a
  street stays dark round a lit house.
- **Moving shadows**: outdoors, shadows follow the clock.
- **Soft shadows and dust**, and figures that you can half see through when they hide.
- **The party's colors from Shattered Lands** in *Wake of the Ravager*, and a lighter map there.
- **Magic items that shine in new ways**, and talk faces and inventory paintings in many more colors.
- **The combat log** at the bottom right. It moves to the bottom left when a figure would be under it. Outside a fight, hold **Alt** to see everything in the picture that you can use, and click a name to go to it.
- **A wide screen for making characters**. Its **SPELLS**, **PSIONICS** and **WEAPONS** buttons open those windows before you click **DONE**.

[The mod's page on the wide view](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#the-wide-view) shows all this with pictures.

#### The HD-2D view

Walls, trees and tents stand up in 3D, and you see the map from an angle. The games play the same in it. It works in both games with the Obsidian
Edition, and it is off at first. To turn it on, tick **HD-2D view** on the Loader's Options tab, or set `DS_HD2D=2`.

- **F7** goes from one angle to the next. There are five, and the normal view comes between the last and the first.
- **The first start with it takes up to two minutes longer**, because the program makes the 3D maps from your game files. They take about 52 MB in the
  folder `hd2d`, and nothing is sent anywhere. Later starts make a map again only if its pictures changed.
- **It needs a graphics card with OpenGL 3.3.** Without one the game shows the normal view.

The HD-2D view is by ElWardoLoco, Preserver Engine project ([MIT licence](https://github.com/daaki85/darksun-recompiled/blob/main/tools/hd2d/LICENSE)).

#### Switching parts of it off

With the mod, use the Loader's Options tab, under **Dark Sun Recompiled: wide view and music**. Without the mod, set an environment variable. On
Windows, open a command prompt in the program's folder, type `set DS_WIDE=0` and then `dsun`. On Linux, start the program with `DS_WIDE=0 ./dsun`.

| What goes | On the Options tab | Environment variable |
|---|---|---|
| The wide picture: you see the original 4:3 one | **Wide view** | `DS_WIDE=0` |
| The map's gliding: it moves in the original's small steps | **Smooth scrolling** | `DS_WIDE_GLIDE=0` |
| More shades of color on the map, and Lifelike light with them | **Richer map colors** | `DS_WIDE_RICH=0` |
| Full-color light and nearly all that comes with it: the lights' longer reach, soft shadows and dust, Moving shadows, Lifelike light, more shades and the lighter map in Wake | **Full color light** | `DS_WIDE_LIGHT=0` |
| The lighter map in *Wake of the Ravager* | **Lighter map in Wake of the Ravager** | `DS_WIDE_LIFT=0` |
| Moving shadows | **Moving shadows** | `DS_WIDE_SUN=0` |
| Lifelike light | **Lifelike light** | `DS_WIDE_RELIEF=0` |
| The lights' longer reach | - | `DS_WIDE_GLOW=0` |
| Soft shadows and dust, and with them more shades, Moving shadows and Lifelike light | - | `DS_WIDE_SOFT=0` |
| The party's colors from Shattered Lands in Wake | - | `DS_WIDE_OWN=0` |
| The new shine on magic items | - | `DS_WIDE_SHINE=0` |
| The repainted talk faces and inventory paintings | - | `DS_WIDE_PAINT=0` |

### The window

- **Move it** by its stone title bar, and **resize it** by its edges or corners. Without the mod you can also hold **Alt** and drag the picture.
- **F11** or **Alt+Enter** switches to full screen and back.
- The two buttons on the bar minimize the game and close it. **Closing it, or Alt+F4, ends the game at once without saving.**
- A window that is too big for your screen is made smaller to fit.

The program remembers these settings in `dsun.ini`, the file beside it. You can change them there while the program is closed:

| Line | What it sets | An environment variable that decides instead |
|---|---|---|
| `window=960x540` | the window's size | `DS_WINDOW=960x540` |
| `fullscreen=0` or `1` | full screen off or on | `DS_FULLSCREEN=0` or `1` |
| `zoom=3` | the map's zoom: 2, 2.5, 3, 4 or 5 | `DS_WIDE_ZOOM=3` |
| `scale=nearest` or `linear` | sharp dots or a smooth picture | |
| `stereo=0` or `1` | [stereo sound](#sound) off or on | `DS_SOUND_STEREO=0` or `1` |
| `echo=0` or `1` | the [underground echo](#sound) off or on | `DS_SOUND_ECHO=0` or `1` |
| `fps=0` or `1` | [the frames a second](#frames-a-second) off or on | `DS_FPS=0` or `1` |

If you start from the mod's Loader, its **Game window** choice sets the size and full screen.

### Frames a second

**F12** shows two numbers in the upper left corner, and hides them again. On a [controller](#with-a-controller), hold RT and press the left stick.

- **FPS** is how many pictures the window shows a second, up to as many as your screen can show. If it is low, your computer can't keep up or is saving
  power.
- **Game** is how many new pictures the game made in that second. That is up to about 70 while the party walks, and few when little moves.

They are off at first, and the program remembers your choice. The mod's Loader has a **Show FPS** box too: the last of the two you used decides.

### Mouse, keys and speed

- **The pointer** is the one from the game. Over the title bar, the window's edges and any black bars you see your desktop's pointer instead. The right
  button opens the games' small menus. On the list of characters, for example, a right click on a place gives NEW, ADD and CANCEL.
- **The keys** are those in the games' manuals, such as I for the inventory and E for Effects. **Tab** opens the game menu. With the mod, **Escape** opens it
  instead, and there are [more keys](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md#the-mods-keys).
- **Walk with the arrow keys**, a step at a time or held. With the mod, W, A, S and D walk too, except in a fight.
- **F6** stops the animations and starts them again. Shattered Lands without the mod has them on **A** instead. This also stops the [people
  and creatures who move while they stand](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#figures-that-move-while-they-stand).
- **Hold Shift** as Wake of the Ravager starts to skip its intro.
- **The game's speed** is the original's, however fast your computer is.

### The pages that the mod adds

The Obsidian Edition adds the Journal, a world map to travel by, a page of the keys and the Merchants' Calendar. You open them from the game
menu (Escape), or with a key on the map: **J** the Journal, **O** the world map, **K** the keys and **C** the calendar. Outside a fight a click on
the date in the combat log opens the calendar too. The game waits while you read. **Done**, Escape or the page's key closes it. [Playing with the
mod](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md) tells how each works.

### With a controller

You can play both games with a game controller, with the Obsidian Edition or without: Xbox, PlayStation and most others, and the built-in
one of a handheld such as the ROG Ally or the Steam Deck. Plug it in before or while you play. There is nothing to switch on. The mouse and
the keys go on working beside it. The names below are an Xbox controller's.

"In a window" means the games' windows, such as the inventory or a shop. A dash means that you don't need the button there. With the mod, the
game lists the buttons too while a controller is connected: press Start, then choose **Keys**.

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
| LT held | shows what can be used (with the mod); A on a name acts on that thing | - | - |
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
| RT + X | take all that fits, while looting (with the mod) | guard |
| RT + Y | sell plain gear, in a shop (with the mod) | wait |
| RT + LB | quick save (without the mod, the save window) | take the move back |
| RT + RB | the load window | the end of move menu |
| RT + D-pad up | cast a spell or use a psionic power | cast a spell or use a psionic power |
| RT + D-pad right | the Journal (without the mod, the spells) | the Journal (without the mod, the spells) |
| RT + D-pad left | the character sheet | the character sheet |
| RT + D-pad down | the combat log (without the mod, Effects) | the combat log (without the mod, Effects) |
| RT + left stick pressed | the frames a second, on or off | the frames a second, on or off |
| RT + Start | Enter | Enter |
| RT + Back | Space | Space (takes the party off computer control) |

In the program's windows, such as the picker and the question before the first build, the D-pad moves between the buttons, A
presses the lit one, and B goes back. Typing a name still needs a keyboard. When you make a character, you can keep
the name that the game suggests.

On [the pages that the mod adds](#the-pages-that-the-mod-adds) (the Journal, the world map, the calendar, Keys) the D-pad does what the arrow
keys do, and the right stick turns the page's list. If you moved the left stick last, A is a click. Otherwise A is Enter.
Start is Enter too, and B closes the page. The other buttons do nothing there.

- **ROG Ally**: set **Control Mode** to **Gamepad** in the Command Center. In Desktop mode the Ally makes its
  buttons act as a mouse and a keyboard, and in Auto it may choose that mode for a game it doesn't know. To tell which
  mode it is in, see which stick moves the pointer: the left one in Gamepad, the right one in Desktop. The game also shows
  a short tip at the top of the picture when it notices Desktop mode.
- **Through Steam**: choose the **Gamepad** template in Steam's controller settings for the game. Otherwise both Steam and the
  program move the pointer.
- **Settings** are lines of `dsun.ini` beside the program: `controller=0` switches it off, `controllerspeed=50` to `200` is
  the pointer's speed (`100` at first), and `controllerswap=1` swaps A and B. If `DS_CONTROLLER=0|1` is set, it
  decides instead of `controller=`.

## Saving and loading

**To save and play on**, press **F1** on the map, in either game: the save window opens. Pick a slot and name
the save. **F2** opens the load window. Neither game saves in a fight. With the Obsidian Edition, **F5** saves at
once. **F9** opens the load window with the newest quick save or autosave chosen, once you have one ([its saves](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/PLAYING-WITH-THE-MOD.md#saving-and-loading)).

**To save and leave *Shattered Lands***, press **F3** for the exit menu ("Exit: save game?"; without the Obsidian
Edition, Escape opens it too). Choose SAVE, then pick a slot and name the save. **Saving from that menu closes the program.** To go on, start the
game again and choose LOAD SAVED GAME on the title menu.

The saves are files in the game's folder, where the games always put them: `SAVE01.SAV` to `SAVE10.SAV`, and
`CHARSAVE.GFF`, the roster of characters. A game saved here loads in DOSBox and the other way round, but DOSBox may read [another copy
of the slot](#where-your-saves-are).

With a [data folder](#starting-without-the-picker), saves and rosters go [into that folder](#where-your-saves-are) instead, and the game's folder is never
changed. A save that isn't in the data folder is read from the game's folder. If the program can't write in the data folder, it shows a message and
doesn't start the game.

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
| This program, from the picker or with `--game`, with the mod or without | The game's folder. This program doesn't read `cloud_saves` there, but with the mod an empty slot of *Wake of the Ravager* [first gets its save from it](#which-saves-the-mod-uses). | The whole game folder |
| RecompLauncher or `--data`, without the mod | `saves/shatteredlands` or `saves/wakeofravager` in the data folder. A save that isn't there is read from the game's folder. | The data folder and the game folder |
| RecompLauncher or `--data`, with the mod | `saves/shatteredlands-obsidian` or `saves/wakeofravager-obsidian` in the data folder. When the mod starts, it [copies some saves there](#which-saves-the-mod-uses). | The data folder and the game folder |
| *Shattered Lands* in DOSBox or DOSBox-X, with the mod or without | `cloud_saves` in the game's folder. A save that isn't there is read from the game's folder itself. | The whole game folder, `cloud_saves` with it |
| *Wake of the Ravager* from GOG's shortcut | `cloud_saves` in the game's folder, then the game's folder itself. | The whole game folder, `cloud_saves` with it |
| *Wake of the Ravager* from the mod's Loader | The game's folder. The Loader first fills its empty slots from `cloud_saves`. | The whole game folder, `cloud_saves` with it |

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
  Do that **before you delete the mod**. That page also tells which folder to use if you play through RecompLauncher or with `--data`.
  If you convert them back, your characters lose their weapon specs and weapon expertise.

## Taking a party to Wake of the Ravager

*Wake of the Ravager* can start with the characters of a *Shattered Lands* save. Which way to use depends on the party:

- **A party that you played with the Obsidian Edition**: click **Obsidian Loader** in the picker, under *Transfer a party*.
- **A party from the game without the mod**: click **SSI transfer** there. It is SSI's utility, which knows only the original game. It would turn the
  mod's items into money bags.

**With Obsidian Loader:**

1. The mod's Loader asks which *Shattered Lands* save to use. Check its date.
2. If *Wake of the Ravager*'s roster already has characters of the same names, it asks whether to replace them. Each
   member of your party replaces only one: if the roster has two of one name and you bring one, the second stays, but if you bring two, both are replaced.
3. It puts the party into that roster with the mod's items, their kits, chosen weapons, ages and ceramic pieces, and shows what came across. Weapons made
   by a spell stay behind.
4. Close that window, and the picker is back. Start *Wake of the Ravager* with the Obsidian Edition and **ADD** the characters on its CREATE
   CHARACTERS screen.

**Take the party to Wake of the Ravager...** in the Loader's window does the same.

**With SSI transfer.** SSI's utility is a DOS program, `CHARTRAN.EXE` in the *Wake of the Ravager* folder, and it shows as text in a window:

1. It shows the two game folders as `C:\DSUN` and `C:\RAVAGER`, whatever they are really called. Press **Enter** to accept them.
2. It lists the saves in the *Shattered Lands* folder, and in the data folder if you use one, with a letter for each. Press the letter of the save you want.
3. It copies that save's characters into *Wake of the Ravager*'s roster, prints their names and ends by itself. Items and spells that the
   sequel doesn't have become money or something similar.

The sequel's CREATE CHARACTERS screen then offers the characters. You can also start the utility from a command prompt with `dsun --transfer`. If the
program doesn't find the games, name them:

```
dsun --transfer --ds1 "C:\GOG Games\Dark Sun Shattered Lands" --ds2 "C:\GOG Games\Dark Sun Wake of the Ravager"
```

## Sound

The games sound as they would with an AdLib and a Sound Blaster card. Nothing needs setting up, and the program ignores the games' sound settings file,
`SOUND.CFG`. *Wake of the Ravager*'s music is CD audio, played from GOG's OGG files. *Shattered Lands*' music comes from the first of these that you
have:

1. an MT-32, if you give the program its ROMs ([MT-32 music](#mt-32-music));
2. a Gravis UltraSound, if you give it the card's patches
   ([Gravis UltraSound music](#gravis-ultrasound-music));
3. otherwise the FM music of an AdLib card.

The program doesn't use a General MIDI synthesizer or a MIDI device on your computer.

Everything is as loud as in GOG's DOSBox (0.74, as GOG sets it up):

- **Speech and effects** follow the SOUND EFFECT VOLUME bar in the game menu. Both games start
  with the bar at half. Raise it if you can't hear the speech well. The mod's Loader starts
  Wake of the Ravager with the bar full, so that its speech is as loud as its music.
- **The FM music** plays at the level DOSBox gives it.
- **The CD's music** plays as it was recorded. No volume bar changes it, in DOSBox or here.

**Stereo sound.** You hear each attack, scream and spell from the left or the right, where it happens in the picture. Those farther away are quieter. Music,
talk, doors and menus stay in the middle. The line `stereo=0` in `dsun.ini` plays every sound from the middle.

**Underground echo.** Sounds echo a little in caves, mines, tunnels and sewers. Outdoors and in houses they don't. The line `echo=0` turns it off.

With the Obsidian Edition, the Loader's Options tab has a switch for each of them.

On Linux, ALSA may print a few configuration errors at start when no sound
device is configured; they are harmless.

### MT-32 music

The games' music was written for the Roland MT-32, and GOG's copy of Shattered Lands even asks for one. This program can imitate one (with
Munt's mt32emu), but it needs the ROMs of an MT-32. They belong to Roland, so they are not included.

With the Obsidian Edition, choose their folder under **MT-32 ROMs** on the Loader's Options tab. Without it:

1. Put `MT32_CONTROL.ROM` and `MT32_PCM.ROM` (or a CM-32L's
   `CM32L_CONTROL.ROM` and `CM32L_PCM.ROM`) in a folder of your choice.
2. Add a line to `dsun.ini` beside the program: `mt32roms=C:\path\to\the\folder`.
3. Start the program. If the ROMs work, the music comes from the MT-32, and the `[mt32]` line in [the log](#where-the-logs-are) confirms it. If not,
   you hear the next music in the [order above](#sound).

### Gravis UltraSound music

Shattered Lands also came with music for the Gravis UltraSound card. This program can play it with the card's instrument files, the GUS patches
(`.pat`), which you have to supply. Either kind works:

- **The patches that came with the card**, in the `MIDI` folder of an UltraSound install
  (`ULTRASND\MIDI`, with `acpiano.pat` and the rest). The instruments are
  found by the game's UltraMID map (`UM206A.INI`, `UM206.INI` or
  `UM200.INI` in the game's folder, the one the game's `SOUND.BAT` would pick
  for those files).
- **A patch set with a TiMidity configuration**, such as eawpats or freepats:
  name its `.cfg` file, or a folder holding `timidity.cfg`, `gravis.cfg`,
  `freepats.cfg`, `ultrasnd.cfg` or `gus.cfg`. The `dir`, `source`, `bank 0`,
  `drumset 0` lines and the instruments' `amp=` and `note=` are read.

With the Obsidian Edition, choose them under **GUS patches** on the Loader's Options tab. Without it:

1. Add a line to `dsun.ini` beside the program:
   `guspatches=C:\ULTRASND\MIDI` (the folder, or the `.cfg` file).
2. Start the program. The `[gus]` line in [the log](#where-the-logs-are) says which patches it took. For a patch that the folder lacks, it plays the
   substitute that the game's map names, or another instrument of the same family.

If you give the program an MT-32's ROMs as well, it uses the MT-32. The instruments play with their loops and volume, but without vibrato,
tremolo, reverb or chorus.

## When something goes wrong

- **A game stays *Not found yet***, or a start without the picker says **"No game found"**: the program did not find the game's
  `DSUN.EXE`. Click the game and [show the program its folder](#the-picker), or write the folder into `dsun.ini`: `ds1=` and the folder for
  Shattered Lands, `ds2=` and the folder for Wake of the Ravager. The program knows each game by the size of GOG's `DSUN.EXE`: 611,408 bytes for
  Shattered Lands, 634,416 for Wake of the Ravager. A file of another size, from another release or changed by a patch, won't do. The log names the size it
  saw.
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
- **"The builder is missing"** or **"The builder can't start"**: a part of the `builder` folder was not unzipped with `dsun.exe`. Unzip the
  release again, whole.
- **"A game is already running"**: a game started from the same
  Obsidian Edition folder is still open. Close it, or go back to it.
- **Wake of the Ravager has no music, and its CD's speech and scenes are missing**: the game's folder
  has no `cd` folder and no `game.gog` [to make it from](#wake-of-the-ravagers-cd). Install the game again from GOG. The log has a line that ends in
  `the CD's files are missing`.
- **"The CD couldn't be unpacked"** (Wake of the Ravager): the message tells you which of two things went wrong. If the game's CD image is damaged or not
  all there, install the game again from GOG. If the files couldn't be written, free 100 MB on the disk of the folder it names, and make sure the
  program can write in that folder. Then start the game again.
- **"The mod's Loader didn't start"**, **"No Python for the mod's Loader"**, or the window opens and closes at once: unzip the release again, whole,
  because the mod's Python comes with it. For a copy of the mod that you installed yourself, run its `Start Obsidian Edition.bat` once, which checks
  Python. If that doesn't help, [report it](#reporting-a-problem) with the logs.
- **The game stops or the screen goes wrong**: start the game again and do what you did. Keep [the
  log](#where-the-logs-are), and [report it](#reporting-a-problem). If the log says `no function at ...`, the game
  reached a part of its code that the build lacks. The next start offers to build the game again with it.
- **The game freezes** (the window stops answering, or the picture stands still): wait ten
  seconds, because it may only be a slow scene. Then [report it](#reporting-a-problem) with the log. If it has a line with
  `a map pass ran away`, the wide map's drawing got stuck, and the line says where. If you started the game from the
  Obsidian Edition's Loader, the Loader also writes a freeze report.
- **No sound**: the program uses the system's default sound device through
  SDL. On Linux, `SDL_AUDIODRIVER=pulseaudio` (or `alsa`) can pick a driver
  when the default fails.
- **The pointer does not match the mouse**: if you made the window an unusual shape, there are black bars around the picture, and the game's
  pointer stops at their edge. If it is wrong in some other way, open a command prompt in the program's folder, type `set DS_TRACE_MOUSE=1` and then
  `dsun`, move the mouse until it happens, and [send the log](#reporting-a-problem).
- **The game quits with a message** (such as a file it could
  not find): the window stays, sometimes black, until you press a key. The message is in the log.

### Reporting a problem

Open an issue in the [issue tracker](https://github.com/daaki85/darksun-recompiled/issues). Please tell us:

- the version of this program (at the foot of [the picker](#the-picker), and in the first lines of the log), and of the mod if you play with it
  (the Loader's title bar shows it);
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
| Windows, with the mod from the picker | The same, and `dsun-picker.log` and `loader.log` beside `dsun.exe` |
| RecompLauncher or `--data` | `dsun.log` in the data folder, and with the mod also `loader.log` there |
| Linux, without a data folder | The program writes to the terminal. To keep it, start it as below. With the mod, `loader.log` beside `dsun` too. |
| The build stopped | `build.log` in the game's folder in `build`. The message's **Show the log** opens it. |
| The game froze or crashed with the mod | The newest zip in the `crash-logs` folder in the mod's folder, if there is one, and the logs above |

```sh
./dsun --game="$HOME/GOG Games/Dark Sun Shattered Lands" 2> log.txt
```

A line that repeats is written at most 300 times. If you are asked for the full log, switch on **Full log** on the Loader's Options tab, or add the
line `log=full` to `dsun.ini`.

## What is not there yet

- Nobody has yet played either game from start to finish on this program. Past the opening areas only parts have been tried. Expect errors
  there and report them.
- Wake of the Ravager zoomed out to 2.5x or 2x: a still figure's idle movement in the outer map
  can lag a fraction of a second behind the game (**F6** stops these movements).
- There is no option to make the picture look like an old CRT screen.

## What it is

*Dark Sun: Shattered Lands* (1993) and *Dark Sun: Wake of the Ravager* (1994) are DOS games. GOG sells them with DOSBox, which imitates a
whole old PC and runs the game in it.

Dark Sun Recompiled translates the game's code into a program for your computer. It imitates only what the game needs around it, such as
the sound card and the mouse. The rules and the dice are still the game's. One program, `dsun`, runs both games. Neither is included: it makes the
code from your copy's `DSUN.EXE` [the first time you start a game](#the-first-start-building-the-game), and reads the rest from your copy
as you play.

## What is in the Windows download

The [Quick start](#on-windows) has the steps to install it. The zip holds one folder, `darksun-recompiled`:

- `dsun.exe`, the program, and `SDL2.dll`, which it needs beside it;
- `builder`, which [builds each game](#the-first-start-building-the-game) from your copy;
- `obsidian-edition`, [the mod](#the-obsidian-edition-that-comes-with-it);
- `recomplauncher.json`, which tells RecompLauncher how to start the games;
- `START-HERE.txt`, the first steps on one page;
- this guide, the README and the licenses of the libraries used.

Two things appear beside `dsun.exe` once you play: a `build` folder with the games it has built, and `dsun.ini`, which holds your settings
and the game folders.

## The first start: building the game

The program you download contains nothing of the games. It makes each game's code on your computer, from your copy, the first time you
start that game:

1. A box asks whether to build the game. Click **Build it**, or **Not now** to go back. If you have the other game too,
   **Build both** builds one after the other. Then you choose what to play, in the picker or, with the Obsidian Edition, in its Loader.
   With the keyboard, Left and Right move the gold outline and arrow, and Return presses the button they mark.
2. A window shows how far the build is, the step it is on, the time so far and, once it can tell, a rough time left. As long as the meter
   moves, it is still working. Escape hides the window, but the build goes on, and the game comes up when it is done. The mod's Loader
   shows the same in its status line.
3. The game starts. Next time it starts at once, until an update needs [another build](#when-it-builds-again).

![The build question for Shattered Lands with the Obsidian Edition: Not now, Build both and Build it on stone buttons, Build it marked with the gold outline and arrow as the one Return presses](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/build-question-hover.png)

![The mouse is over row 1. The gold arrow marks row 3, which Return selects.](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/picker-hover.png)

In the picker, **Build** on a button means that the game has to be built first. **Launch** means that it is built and starts at once.

**How long it takes** depends on your computer. Expect a few minutes for a game, longer for a game with the mod, and under a minute for the
party transfer ([measured times](https://github.com/daaki85/darksun-recompiled/blob/main/docs/research/FIRST-BUILD-TIMES.md)). The
compiler is GCC, which comes with the program. If it fails, the program uses another one, TinyCC. That takes only seconds, but the game then
runs at about a third of the speed, and on a slow PC that can be slower than in DOSBox.

**Where it goes.** Each game has a folder in `build`, beside the program or in [the data folder](#starting-without-the-picker) if you use
one: `ds1` is Shattered Lands, `ds2` Wake of the Ravager, `ds1o` and `ds2o` the same games with the Obsidian Edition, and `ct` the party transfer. Each
takes nearly 60 MB, or more with the mod. Nothing is downloaded, and nothing is sent anywhere.

### When it builds again

Before a game starts, the program asks to build it again in these cases:

- You updated this program or the mod, and the game's code has to change with it.
- You changed an option that changes the game's code, such as **Steady pace** in the mod's Loader.
- The game's `DSUN.EXE` has changed, or its [translation](https://github.com/daaki85/darksun-recompiled/blob/main/docs/TRANSLATING.md).
- Last time, the game stopped at a part of its code that the build lacks.

Click **Build it**. If the build you have still works, the other button is **Just launch**, which plays it as it is. Otherwise it is
**Not now**, and the game doesn't start.

**To build a game again yourself**, click the small **Rebuild** button at the right of the game's button in the picker, or press R while the game's button is
lit. For a game without the mod you can also start `dsun --rebuild` once. Both ask first. Don't delete the folder you installed the game in: your
saves can be there.

**If a build fails** or you stop it, the game you had stays as it was, and a message tells you why. `build.log` in the game's
folder in `build` has more.

## Starting a game

### The picker

The **picker** is the window where you choose a game. It opens when you start the program with no option. Click a button, or press its
number and then Return. A gold outline and arrow mark the button that Return presses: at first the one you chose last time. Click **Exit** or
press Escape to close the picker.

- **Obsidian Edition**: either game with the mod. The mod's Loader opens, makes the game's files ready and starts the game with the options
  saved in its Options tab. The title of the game's window then ends in *(Obsidian Edition)*.
- **Without the mod**: either game as GOG ships it.
- **Transfer a party**: takes your characters from *Shattered Lands* to *Wake of the Ravager*. It is there when both games are found.
  [Which of its two buttons to use](#taking-a-party-to-wake-of-the-ravager) depends on the party.

The picker and the program's other boxes have no title bar. To move one, drag its picture anywhere but on a button.

**A button that can't start a game yet** says why:

- *Not found yet*: click it, then **Pick folder**, and choose the game's folder, the one with `DSUN.EXE`. For a game you [only
  downloaded](#playing-without-installing-the-games), choose **Pick installer**. Then click the game again.
- *Needs Wake of the Ravager too, which isn't found yet* (or *Shattered Lands*): the mod needs [both
  games](#the-obsidian-edition-needs-both-games).
- *The mod's folder is missing*: the `obsidian-edition` folder that comes with the program is missing. Unzip the release
  again, whole. To play a copy that you downloaded separately, see [Installing the mod yourself](#installing-the-mod-yourself).

  ![The picker with no mod found. Rows 1 and 2 say that the mod's folder is missing, and rows 3 and 4 are the games as GOG ships them](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/6-picker.png)

**When a newer version of the program is out**, a line at the foot tells you. **Open its page** (or N) opens the download page in
your browser. The program downloads nothing itself. To know, it asks GitHub for the newest version's number each time the picker opens, and
it sends nothing about you. With no internet there is no line, and the start doesn't wait for one. **Stop telling me** ends this, also in the
mod's Loader when you open it from this program. To have it back, delete the line `newversion=0` from `dsun.ini`. The program doesn't ask when RecompLauncher
starts it, because RecompLauncher brings new versions itself, or when you start it with `--data`.

#### The Obsidian Edition needs both games

The Obsidian Edition starts only with both games on the computer, whichever one you play, because it takes pictures from the files of
both. GOG and Steam sell the two together, so you probably have both already: install the missing one.

If one isn't found, click the game's OBSIDIAN EDITION button. A box asks for the missing game:

- **Pick folder** if it is installed somewhere the program doesn't look. For the game you aren't playing any copy will do: GOG's, Steam's or the
  original disc's.
- **Pick installer** if you [only downloaded it](#playing-without-installing-the-games).
- **Back** if you don't have it yet. Nothing starts and nothing changes.

![The box for the missing game: Obsidian Edition needs both games, with the buttons Back, Pick installer and Pick folder](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/17-other-game.png)

The program remembers the folder. The games **Without the mod** need only the one you play.

### Where it looks for the games

Before the picker opens, the program looks for each game in these places, in this order:

1. `game/ds1` (Shattered Lands) or `game/ds2` (Wake of the Ravager) beside the program, and beside the folder it was started from.
2. The folder that `dsun.ini` names.
3. The usual folders of GOG and Steam, if the game's folder there still has a name that GOG or Steam gives it:
   - on Windows, on drives C to H: `GOG Games`, `GOG Galaxy\Games` (also under `Program Files`), `Games`, and Steam's `Program Files (x86)\Steam`
     and `SteamLibrary`;
   - on Linux: `~/GOG Games`, `~/.wine/drive_c/GOG Games`, `~/Games`, `~/.local/share/games`, and the games under `~/Games/Heroic` and
     `~/.local/share/Steam/steamapps/common`.

A game that is somewhere else says *Not found yet* until you [show the program its folder](#the-picker).

### Starting without the picker

Most players never need this section. To start a game at once, for example from a shortcut, give the program an option:

| Option | What it does |
|---|---|
| `--game <folder>` | starts the game in that folder, without the mod |
| `--obsidian --game=<folder>` | starts that game with [the mod that comes with the program](#the-obsidian-edition-that-comes-with-it), through its Loader |
| `--transfer` | starts [SSI's party transfer](#taking-a-party-to-wake-of-the-ravager) |
| `--data <folder>` | keeps everything the program writes in that folder, the **data folder**: `dsun.ini`, `build`, the unpacked CD, the log and [the saves](#where-your-saves-are). The game's folder stays untouched |
| `--rebuild` | asks whether to [build the game again](#when-it-builds-again), then starts it (a game without the mod) |
| `--build-only`, with `--game` | builds that game without starting it |
| `--mod <folder>` | starts the mod's prepared files without its Loader |

On Windows, open a command prompt in the program's folder and type, for example, `dsun --game "C:\GOG Games\Dark Sun Shattered Lands"`. For a
shortcut, make one to `dsun.exe`, open its **Properties** and add ` --game "C:\GOG Games\Dark Sun Shattered Lands"` at the end of **Target**, after
the closing quote.

You can also name the games' folders in `dsun.ini`, one line for each, with no quotes: `ds1=C:\where\it\is` for Shattered Lands and `ds2=` for Wake of
the Ravager. Delete a line to be asked again.

**For launchers and scripts.** RecompLauncher uses these, and other launchers can:

- `--game-ds1=<folder>` and `--game-ds2=<folder>` are `--game` for one game. If the folder holds the other game, the program tells you and starts nothing.
- `--prepare --game=<folder>` builds the game without a window. It prints lines such as `progress 0.NN <text>`, or `progress 1 Already built` if
  the build is up to date.
- Two environment variables work as well: `RECOMPLAUNCHER_DATA` names the data folder, as `--data` does, and `DS_GAME=ds1` or `DS_GAME=ds2` starts that
  game if the program finds it.
- With `--headless`, or on Linux with no display, the program starts the first game it finds, or says *No game found*.

## Wake of the Ravager's CD

*Wake of the Ravager* came on a CD. GOG puts the CD's files in one file, `game.gog`, in the game's folder, and its music beside it as
`MUSIC\TrackNN.ogg`. You don't have to install or mount anything.

The first time you start the game, the program unpacks `game.gog` into a folder called `cd` in the game's folder. This takes a few seconds and
about 90 MB, and the program must be able to write there. With a [data folder](#starting-without-the-picker) it unpacks into `cache/ds2` in that
folder instead. If the game's folder already has a `cd` folder, it reads that one.

If the music or the speech is missing, or a message says that the CD couldn't be unpacked, see [When something goes
wrong](#when-something-goes-wrong).

## The Obsidian Edition mod

### The Obsidian Edition that comes with it

Each release carries the Obsidian Edition it was made for, in the `obsidian-edition` folder beside the program, with the Python its Loader
needs. The mod is a separate program under another license (GPL 3, the folder's `LICENSE`).

**If you have more than one copy of the mod**, the version you played last starts again. The program asks before another one
takes its place:

- **A newer one is there**, as after an update. The first OBSIDIAN EDITION button you press asks which to play, **New
  version** or **Old version**. **Start fresh** plays the new version [with nothing copied](#starting-fresh).
- **You have the same version in another folder too**, with a Journal or saves in it. It asks once: **Copy** brings them
  over, **Start fresh** leaves them where they are, and **Other one** plays the version in that folder from then on. If you have played the mod that came with the program both
  with a data folder and without one, it asks about that too, because each keeps a separate Journal and named saves.
- **The one you played last isn't there**, for example because its drive is off. A message tells you once. **Start anyway** plays without your
  files, and the program asks about them when the folder is back, even if you have played another old version meanwhile. If you moved the
  whole games folder, the message names the folder it found in the new place, and **Start anyway** goes on with that one.

**Where it looks for an older one.** The folder can have any name. It can be in the program's folder, beside it, or beside the folder that holds
it: `C:\Games\Dark-Sun-Shattered-Lands-Obsidian-Edition-2.21.7`, for example, if the program is in
`C:\Games\Recompiled-0.3.9\darksun-recompiled`. The program also finds three others: a copy of the mod that you unzipped the program into, a copy
that came with an earlier release of the program, and a copy that `dsun.ini` names.

**If you have a newer version of the mod** in one of these places, that one is played instead of the program's. To go back to the program's, move
the newer one away. Your files stay in the newer one, because nothing is copied from a newer version to an older one. A mod that came with a newer release of
this program doesn't count, since it was made for that release.

#### Bringing your files from an older version

**New version** first copies what is yours from the old folder: the Loader's settings, both **Named saves** folders, the
**Journal**, `area-test-saves` and the areas you made. From `dos` it takes the lists your saves need: `RAVITEMS.GFF`, and
`sl-area-items.json` and `wotr-area-items.json` for the maps you made. The old folder stays as it is. You are asked until
every file is in the new folder. The saves in the game's save window are not
copied, because both versions [read them where they are](#where-your-saves-are).

Most players need nothing more. The special cases:

**Before the copy**

- Close the old version first. While it plays, or one of its files is being written, a message asks you to close it.
- If you have several other versions, a list asks which one to copy from. It shows each folder with its version and, if its files tell, when you
  last played it. The program copies or starts only the one you pick, and doesn't ask about the others again. **Start fresh** copies from none of them.

  ![The list, from an update to 3.0.8: Copy your things into 3.0.8, with a row each for 3.0.6 and 3.0.4 and the buttons Start fresh and Back](https://raw.githubusercontent.com/daaki85/darksun-recompiled/main/docs/img/install/18-which-old-version.png)

- If you picked the wrong one, delete `carried-over.txt` in the new mod folder, start again and choose the right one. The files that are in the new folder
  already stay, and those that differ are put beside them.
- If the area editor was cut off before you saved a map, that map isn't copied. The question tells you about it. Open the old
  version's area editor once more, and it offers you the map.
- If an area test in another version's area editor was cut short, a message tells you before anything is copied. It comes even if
  you were asked about that version before. **Old version** (**Other one** if it is as new) starts that version, which puts your
  saves back. Then close it and start the program again.

**Two files with one name**

- A file that is already in the new folder is never replaced. If the old folder has a different file of the same name, the old
  file is put beside the new one, with `Older version -` before its name.
- That can happen to your options, if you opened the new version before you brought them over. You then have two files. To use the old options, close the
  mod, move the new `settings.json` somewhere safe and rename `Older version - settings.json` to `settings.json`.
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

- If you play the old version again for a while, the new one copies what has changed there when you return. Only the old Journal's new entries
  stay apart. They are in the file `Older version - journal.jsonl`, beside the new Journal, and the game doesn't show them. The two Journals
  can't be joined, because each one numbers its entries and your saves use those numbers.
- What isn't copied either: the old version's crash reports, its logs, and any of the program's files that you changed.

#### Starting fresh

**Start fresh** plays the new version without your options, Journal, named saves and maps. They stay in the old folders, and the program doesn't ask
about those folders again. The saves in the game's save window are there all the same, because both versions [read them where they
are](#where-your-saves-are). If an area test in an old version was cut short, that version [has to put your
saves back](#bringing-your-files-from-an-older-version) first.

**To copy your files later**, close the game and the Loader, delete `carried-over.txt` in the new mod folder and start the program again. That folder is
`obsidian-edition` beside the program, or in your data folder if you use one. The question comes back, and **New version** copies your files. What you
made in the new version stays, and [files with one name](#bringing-your-files-from-an-older-version) are put side by side. Your old Journal is then kept
in a file beside the new one, and the game doesn't show it. So if you want your old Journal, copy it before you play.

#### Staying with the old version

**Old version** starts the one you had, now and next time. The picker shows its version if it is older than the one that came with the program. The program asks
again when a newer release comes. To be asked sooner, delete the `oldmod=` line in `dsun.ini`. What you have played in the old one since is then
copied too. Don't delete the lines `mod=`, `mod2=` and so on, because they may be the only record of where your files are.

#### Which saves the mod uses

Without a data folder both versions use the same saves, in the game's folder. A game saved in the newer one may not load in the older.
For *Wake of the Ravager* the Loader also copies a save from `cloud_saves` into a slot that is empty in the game's folder.

**With a data folder**, as when RecompLauncher starts the program, the mod runs from a copy in `obsidian-edition` under that folder. Its saves are in
`saves/shatteredlands-obsidian` and `saves/wakeofravager-obsidian`, apart from those of the games without the mod. The game's folder is not changed.

- **Saves from the game's folder.** A save that only the game's folder or its `cloud_saves` has is copied to the mod's saves when the mod starts. If both
  have a save in one slot, *Shattered Lands* gets the newer, and the Loader names the other. If you then save in that slot in the game's folder again,
  say in DOSBox, the next start copies the new save and keeps the first copy beside it, with `.BAK` after its name. If you have saved over the
  copy yourself, nothing is copied.
- **Updates.** An update of the program brings the mod's copy up to date and keeps what is yours in it: the Loader's settings, named saves, the
  Journal and the areas you made. If the mod has a new area with the same name as one of yours, yours becomes `Older version - NAME.json.kept`.
  If a file of the mod is missing or cut short, the next start puts it back.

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

The Loader's Options tab has a section **Dark Sun Recompiled: wide view and music** for the settings that only this program reads. [The
mod's page on Dark Sun
Recompiled](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/RECOMPILED.md#its-options)
describes each. A setting you change there wins over the same line in `dsun.ini`.

**Some choices need another build.** A choice that changes the game's code, such as **Steady pace**, does. The program keeps two
builds of each game with the mod, so once both settings are built you can switch between them at once. [The Options tab at a
glance](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/LOADER.md#the-options-tab-at-a-glance)
says when each of the other choices takes effect. If a switch still seems stuck, the picker's **Rebuild** builds the game again.

**A mod newer than this program** can still be built, but the build may lack a part of the game's code. The game then stops
when it reaches that part, and the next start asks to build it again with the part in it. The message **The game may stop
partway** warns you when that is likely.
